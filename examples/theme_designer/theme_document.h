/** @file theme_document.h @brief Theme fields, versioned text documents and source export. */
#ifndef TACTIK_EXAMPLE_THEME_DOCUMENT_H
#define TACTIK_EXAMPLE_THEME_DOCUMENT_H

#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** @brief Mapping for one RGB color in the editable theme. */
typedef struct theme_color_field
{
    const char *key, *label;
    size_t offset;
} theme_color_field;

/** @brief Mapping and accepted range for one sizing or typography property. */
typedef struct theme_int_field
{
    const char *key, *label;
    size_t offset;
    int minimum, maximum;
} theme_int_field;

#define THEME_COLOR(field, label) { #field, label, offsetof(tkui_theme_utf8, field) }
static const theme_color_field theme_colors[] = { THEME_COLOR(background, "Window background"),
                                                  THEME_COLOR(surface, "Surface"),
                                                  THEME_COLOR(surface_raised, "Raised surface"),
                                                  THEME_COLOR(text, "Text"),
                                                  THEME_COLOR(muted, "Secondary text"),
                                                  THEME_COLOR(border, "Decorative border"),
                                                  THEME_COLOR(control_border, "Input border"),
                                                  THEME_COLOR(accent, "Accent"),
                                                  THEME_COLOR(accent_text, "Text on accent"),
                                                  THEME_COLOR(hover, "Hover"),
                                                  THEME_COLOR(pressed, "Pressed"),
                                                  THEME_COLOR(disabled, "Disabled"),
                                                  THEME_COLOR(focus, "Keyboard focus"),
                                                  THEME_COLOR(error, "Validation error"),
                                                  THEME_COLOR(success, "Success"),
                                                  THEME_COLOR(panel_border, "Panel outline"),
                                                  THEME_COLOR(shortcut_background,
                                                              "Shortcut background") };
#undef THEME_COLOR

#define THEME_INT(field, label, min, max)                                                          \
    { #field, label, offsetof(tkui_theme_utf8, field), min, max }
static const theme_int_field theme_integers[] = {
    THEME_INT(font_size, "Font size (DIP)", 1, 96),
    THEME_INT(font_weight, "Font weight", 0, 1000),
    THEME_INT(spacing, "Spacing (DIP)", 0, 256),
    THEME_INT(control_height, "Control height (DIP)", 1, 256),
    THEME_INT(radius, "Corner radius (DIP)", 0, 64),
    THEME_INT(font_italic, "Italic", 0, 1),
    THEME_INT(font_underline, "Underline", 0, 1),
    THEME_INT(font_strikeout, "Strikethrough", 0, 1)
};
#undef THEME_INT

enum
{
    THEME_COLOR_COUNT = sizeof(theme_colors) / sizeof(*theme_colors),
    THEME_INT_COUNT = sizeof(theme_integers) / sizeof(*theme_integers),
    THEME_OUTPUT_CAPACITY = 4096
};

/** @brief Version line shared by file parsing and export. */
static const char theme_header[] = "TactikUI Theme 1";

/**
 * @brief Gets the address of a palette member by its table index.
 * @param theme Borrowed editable theme, not NULL.
 * @param index Index in theme_colors.
 * @return Borrowed address of the RGB member.
 */
static tkui_color *theme_color_at(tkui_theme_utf8 *theme, int index)
{
    return (tkui_color *)((unsigned char *)theme + theme_colors[index].offset);
}

/**
 * @brief Gets the address of an integer member by its table index.
 * @param theme Borrowed editable theme, not NULL.
 * @param index Index in theme_integers.
 * @return Borrowed address of the integer member.
 */
static int *theme_int_at(tkui_theme_utf8 *theme, int index)
{
    return (int *)((unsigned char *)theme + theme_integers[index].offset);
}

/**
 * @brief Splits the next document line and removes the optional CR from CRLF.
 * @param cursor Borrowed pointer to the next mutable line, which can be NULL at EOF.
 * @return Borrowed line without its terminator, or NULL when exhausted.
 */
static char *theme_next_line(char **cursor)
{
    char *line = *cursor;
    if (line)
    {
        char *end = strchr(line, '\n');
        *cursor = end ? end + 1 : NULL;
        if (!end)
        {
            end = line + strlen(line);
        }
        if (end > line && end[-1] == '\r')
        {
            --end;
        }
        *end = '\0';
    }
    return line;
}

/**
 * @brief Parses a bounded version-one document with optional colors and surface lighting.
 * @param data Borrowed mutable NUL-terminated text with no embedded NUL, not NULL.
 * @param output Borrowed result updated only when the full document is valid, not NULL.
 * @return Nonzero on success, zero on malformed or unsupported data.
 */
static int theme_parse(char *data, tkui_theme_utf8 *output)
{
    tkui_theme_utf8 theme = { 0 };
    const unsigned font_bit = 1u << (THEME_COLOR_COUNT + THEME_INT_COUNT);
    const unsigned surface_effect_bit = font_bit << 1;
    const unsigned optional_fields = (7u << (THEME_COLOR_COUNT - 3)) | surface_effect_bit;
    unsigned fields = 0;
    char *line = theme_next_line(&data);
    if (strncmp(line, "\357\273\277", 3) == 0)
    {
        line += 3;
    }
    if (strcmp(line, theme_header))
    {
        return 0;
    }
    while ((line = theme_next_line(&data)) != NULL)
    {
        char *value, *end;
        unsigned bit = 0;
        int index;
        if (!*line)
        {
            continue;
        }
        value = strchr(line, '=');
        if (!value)
        {
            return 0;
        }
        *value++ = '\0';
        if (!strcmp(line, "font_family"))
        {
            size_t bytes = strlen(value);
            if (!bytes || bytes >= sizeof(theme.font_family) || strchr(value, '\r'))
            {
                return 0;
            }
            memcpy(theme.font_family, value, bytes + 1);
            bit = font_bit;
        }
        else if (!strcmp(line, "surface_effect"))
        {
            if (!strcmp(value, "neumorphic"))
            {
                theme.surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;
            }
            else if (strcmp(value, "none"))
            {
                return 0;
            }
            bit = surface_effect_bit;
        }
        for (index = 0; index < THEME_COLOR_COUNT && !bit; ++index)
        {
            if (!strcmp(line, theme_colors[index].key))
            {
                if (*value != '#' || strlen(value + 1) != 6 ||
                    strspn(value + 1, "0123456789ABCDEFabcdef") != 6)
                {
                    return 0;
                }
                *theme_color_at(&theme, index) = (tkui_color)strtoul(value + 1, NULL, 16);
                bit = 1u << index;
            }
        }
        for (index = 0; index < THEME_INT_COUNT && !bit; ++index)
        {
            const theme_int_field *field = &theme_integers[index];
            if (!strcmp(line, field->key))
            {
                long number = strtol(value, &end, 10);
                if (end == value || *end || number < field->minimum || number > field->maximum)
                {
                    return 0;
                }
                *theme_int_at(&theme, index) = (int)number;
                bit = 1u << (THEME_COLOR_COUNT + index);
            }
        }
        if (!bit || (fields & bit))
        {
            return 0;
        }
        fields |= bit;
    }
    if ((fields | optional_fields) != (surface_effect_bit << 1) - 1 ||
        !tkui_utf8_validate(theme.font_family))
    {
        return 0;
    }
    *output = theme;
    return 1;
}

/**
 * @brief Formats an editable document or installer, writing the optional surface effect if enabled.
 * @param theme Borrowed valid theme, not NULL.
 * @param format Zero for a theme document, one for C, two for C++.
 * @param output Borrowed writeable buffer of THEME_OUTPUT_CAPACITY bytes.
 * @return Number of bytes written, excluding the terminating NUL.
 */
static size_t theme_format(tkui_theme_utf8 *theme, int format, char output[THEME_OUTPUT_CAPACITY])
{
    /* All fields are bounded, including the worst case four source bytes per font byte. */
    char *next = output;
    const unsigned char *font = (const unsigned char *)theme->font_family;
    int index;
    if (format == 2)
    {
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY,
                         "#include <tactik/tkui_utf8.hpp>\n\n"
                         "tactik::status apply_custom_theme(tactik::application& app)\n"
                         "{\n    tactik::utf8::theme theme = {};\n");
    }
    else if (format == 1)
    {
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY,
                         "#include <tactik/tkui_utf8.h>\n\n"
                         "tkui_status apply_custom_theme(tkui_app *app)\n"
                         "{\n    tkui_theme_utf8 theme = { 0 };\n");
    }
    else
    {
        next += snprintf(next, THEME_OUTPUT_CAPACITY, "%s\n", theme_header);
    }
    for (index = 0; index < THEME_COLOR_COUNT; ++index)
    {
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY - (size_t)(next - output),
                         format ? "    theme.%s = 0x%06Xu;\n" : "%s=#%06X\n",
                         theme_colors[index].key,
                         (unsigned)*theme_color_at(theme, index));
    }
    for (index = 0; index < THEME_INT_COUNT; ++index)
    {
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY - (size_t)(next - output),
                         format ? "    theme.%s = %d;\n" : "%s=%d\n",
                         theme_integers[index].key,
                         *theme_int_at(theme, index));
    }
    if (theme->surface_effect == TKUI_SURFACE_EFFECT_NEUMORPHIC)
    {
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY - (size_t)(next - output),
                         "%s",
                         format ? "    theme.surface_effect = TKUI_SURFACE_EFFECT_NEUMORPHIC;\n"
                                : "surface_effect=neumorphic\n");
    }
    if (format)
    {
        next += snprintf(
            next, THEME_OUTPUT_CAPACITY - (size_t)(next - output), "    const char family[] = \"");
        for (; *font; ++font)
        {
            if (*font >= 32 && *font <= 126 && !strchr("\\\"?", *font))
            {
                *next++ = (char)*font;
            }
            else
            {
                next += snprintf(next,
                                 THEME_OUTPUT_CAPACITY - (size_t)(next - output),
                                 "\\%03o",
                                 (unsigned)*font);
            }
        }
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY - (size_t)(next - output),
                         "\";\n"
                         "    for (unsigned i = 0; i < sizeof(family); ++i)\n"
                         "    {\n        theme.font_family[i] = family[i];\n    }\n"
                         "    return %s;\n}\n",
                         format == 2 ? "tactik::utf8::set_theme(app, theme)"
                                     : "tkui_app_set_theme_utf8(app, &theme)");
    }
    else
    {
        next += snprintf(next,
                         THEME_OUTPUT_CAPACITY - (size_t)(next - output),
                         "font_family=%s\n",
                         theme->font_family);
    }
    return (size_t)(next - output);
}

/**
 * @brief Reads and parses a bounded theme file using a UTF-8 filesystem path.
 * @param path Borrowed UTF-8 path, not NULL.
 * @param output Borrowed destination updated on success only, not NULL.
 * @return Nonzero on success, zero on I/O or format error.
 */
static int theme_load(const char *path, tkui_theme_utf8 *output)
{
    char data[THEME_OUTPUT_CAPACITY];
    SDL_IOStream *file = SDL_IOFromFile(path, "rb");
    size_t bytes = 0;
    int complete;
    if (!file)
    {
        return 0;
    }
    while (bytes < sizeof(data))
    {
        size_t count = SDL_ReadIO(file, data + bytes, sizeof(data) - bytes);
        if (!count)
        {
            break;
        }
        bytes += count;
    }
    complete = SDL_GetIOStatus(file) == SDL_IO_STATUS_EOF;
    if (!SDL_CloseIO(file) || !complete || bytes >= sizeof(data) || memchr(data, 0, bytes))
    {
        return 0;
    }
    data[bytes] = '\0';
    return theme_parse(data, output);
}

/**
 * @brief Saves a theme by replacing the destination only after a complete write.
 * @param path Borrowed UTF-8 destination path, not NULL.
 * @param theme Borrowed valid document, not NULL.
 * @return Nonzero on success; zero on write/rename failure with the old file preserved.
 */
static int theme_save(const char *path, tkui_theme_utf8 *theme)
{
    char data[THEME_OUTPUT_CAPACITY];
    char *temporary = NULL;
    int saved;
    size_t bytes = theme_format(theme, 0, data);
    if (SDL_asprintf(
            &temporary, "%s.%llu.tmp", path, (unsigned long long)SDL_GetPerformanceCounter()) < 0)
    {
        return 0;
    }
    saved = SDL_SaveFile(temporary, data, bytes) && SDL_RenamePath(temporary, path);
    if (!saved)
    {
        SDL_RemovePath(temporary);
    }
    SDL_free(temporary);
    return saved;
}
#endif
