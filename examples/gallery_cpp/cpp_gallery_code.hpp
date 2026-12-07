/** @file cpp_gallery_code.hpp @brief C++ editing page with search and diagnostics. */
#ifndef TACTIK_CPP_GALLERY_CODE_HPP
#define TACTIK_CPP_GALLERY_CODE_HPP

#include <tactik/tkui_utf8.hpp>
#include "../shared/frame_time_source.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
#include <SDL3/SDL_surface.h>
#endif

namespace gallery
{
/** @brief The tab state lives until the window to which its components belong is destroyed. */
struct code_page
{
    tactik::code_editor editor;
    tactik::combo_box language;
    tactik::label title, message, position;
    tactik::edit_line search, replacement;
    tactik::checkbox regex, read_only, whitespace;
    tactik::button find_next, replace_all;
    tactik::status result = tactik::status_codes::ok;

    /**
     * @brief Saves the first error of the page preparation or operation.
     * @param status The result of an object API call.
     * @return Returns nothing, successful operations retain the previous error.
     */
    void remember(tactik::status status) noexcept
    {
        if (result == tactik::status_codes::ok)
        {
            result = status;
        }
    }

    /**
     * @brief Sets the wrapping, hints, markers and warning on sample fragments.
     * @return Returns nothing, the editor copies the current revision data.
     */
    void annotate() noexcept
    {
        const char *source = demo_frame_source;
        const size_t function = std::strstr(source, "double mean_frame_ms") - source;
        const size_t total = std::strstr(source, "total =") - source;
        const size_t sum = std::strstr(source, "total +=") - source;
        const size_t divisor = std::strstr(source, "/ count;") - source + 2;
        const tactik::code_annotation annotations[] = {
            { TKUI_CODE_ANNOTATION_FOLD, function, sizeof(demo_frame_source) - 3, nullptr, 0 },
            { TKUI_CODE_ANNOTATION_LENS, function, function, "0 references", 0 },
            { TKUI_CODE_ANNOTATION_INLAY, total + 5, total + 5, ": double", 0 },
            { TKUI_CODE_ANNOTATION_BREAKPOINT, sum, sum, nullptr, 0 },
            { TKUI_CODE_ANNOTATION_DIFF, total, total, nullptr, 0 }
        };
        remember(editor.set_annotations(annotations, sizeof(annotations) / sizeof(annotations[0])));
        const tactik::code_diagnostic diagnostic = {
            divisor,
            divisor + 5,
            TKUI_CODE_DIAGNOSTIC_WARNING,
            "Review precision when converting count to double",
            "Demo analyzer",
            "W001"
        };
        remember(editor.set_diagnostics(&diagnostic, 1));
    }

    /**
     * @brief Changes the breakmark on the specified line without losing the remaining annotations.
     * @param line The index of a logical string from zero, outside the document is ignored.
     * @return Returns nothing, memory allocation failure saves editor annotations.
     */
    void toggle_breakpoint(size_t line) noexcept
    {
        const auto doc = editor.document_view();
        if (line >= doc.line_count())
        {
            return;
        }
        size_t count = 0;
        const auto *current = editor.annotations(count);
        if (count >= SIZE_MAX / sizeof(tactik::code_annotation))
        {
            remember(TKUI_ERROR_MEMORY);
            return;
        }
        std::unique_ptr<tactik::code_annotation[]> items(new (std::nothrow)
                                                             tactik::code_annotation[count + 1]);
        if (!items)
        {
            remember(TKUI_ERROR_MEMORY);
            return;
        }
        size_t used = 0;
        for (size_t i = 0; i < count; ++i)
        {
            if (current[i].kind != TKUI_CODE_ANNOTATION_BREAKPOINT ||
                doc.line_at(current[i].first) != line)
            {
                items[used++] = current[i];
            }
        }
        const bool added = used == count;
        if (added)
        {
            const size_t byte = doc.line_start(line);
            items[used++] = { TKUI_CODE_ANNOTATION_BREAKPOINT, byte, byte, nullptr, 0 };
        }
        remember(editor.set_annotations(items.get(), used));
        char text[96];
        std::snprintf(
            text, sizeof(text), "Breakpoint %s on line %zu", added ? "set" : "cleared", line + 1);
        remember(tactik::utf8::set_text(message, text));
    }

    /**
     * @brief Updates the row and graphem column of the main cart and the number of selections.
     * @return Does not return anything, writes the coordinates from the unit to the status line.
     */
    void refresh_position() noexcept
    {
        const auto doc = editor.document_view();
        const size_t byte = doc.selection(0).caret;
        const size_t count = doc.selection_count();
        char text[128];
        std::snprintf(text,
                      sizeof(text),
                      "Ln %zu   Col %zu   |   %zu %s",
                      doc.line_at(byte) + 1,
                      doc.column(byte) + 1,
                      count,
                      count == 1 ? "cursor" : "cursors");
        remember(tactik::utf8::set_text(position, text));
    }

    /**
     * @brief Displays diagnostic information at the pointer or main cart position.
     * @param byte UTF-8 offset from the beginning of the document or SIZE_MAX when the pointer exits.
     * @return Returns nothing, copies text to the status bar.
     */
    void show_diagnostic(size_t byte) noexcept
    {
        const auto *item = editor.diagnostic_at(byte);
        if (!item)
        {
            remember(message.text(L"F8: next diagnostic | Shift+F8: previous").status());
            return;
        }
        char text[256];
        std::snprintf(text,
                      sizeof(text),
                      "%s %s: %s",
                      item->source ? item->source : "Diagnostic",
                      item->code ? item->code : "",
                      item->message);
        remember(tactik::utf8::set_text(message, text));
    }

    /** @brief Action with current template and regular expression flag. */
    enum class search_action
    {
        count,
        next,
        replace
    };

    /**
     * @brief Counts matches, selects the next, or replaces all with one undo command.
     * @param action Requested action; overwrite is only available if editing is allowed.
     * @return Returns nothing, the user gets a description of the result or error of the template.
     */
    void query(search_action action) noexcept
    {
        char pattern[4 * 257], substitute[4 * 257], text[96];
        size_t count = 0;
        const unsigned flags = regex.is_checked() ? TKUI_CODE_SEARCH_REGEX : 0;
        const char *description = "Enter a search term";
        if (!tactik::utf8::get_text(search, pattern, sizeof(pattern)) ||
            !tactik::utf8::get_text(replacement, substitute, sizeof(substitute)))
        {
            description = "Could not read the search fields";
        }
        else if (*pattern)
        {
            const auto doc = editor.document_view();
            if (action == search_action::replace && editor.read_only())
            {
                description = "Read only";
            }
            else if (action == search_action::replace &&
                     editor.replace_all(pattern, substitute, flags, count) != TKUI_OK)
            {
                description = "Could not apply the search pattern";
            }
            else if (action != search_action::replace && !doc.count_matches(pattern, flags, count))
            {
                description = "Invalid search pattern";
            }
            else
            {
                const int found =
                    action == search_action::next && count ? editor.find(pattern, flags) : 0;
                if (found > 0)
                {
                    const auto selection = doc.selection(0);
                    remember(editor.reveal_range(
                        selection.anchor, selection.caret, TKUI_CODE_REVEAL_CENTER_IF_OUTSIDE));
                }
                std::snprintf(text,
                              sizeof(text),
                              "%s%zu %s",
                              action == search_action::replace ? "Replaced " : "",
                              count,
                              count == 1 ? "match" : "matches");
                description = found < 0 ? "Could not select this match" : text;
            }
        }
        remember(tactik::utf8::set_text(message, description));
    }

    /**
     * @brief Selects the built-in highlighting or demonstration rules for the frames lexicon.
     * @return Nothing returned, editor saves text and history when changing scheme.
     */
    void select_language() noexcept
    {
        const int index = language.current_index();
        if (index != TKUI_CODE_LANGUAGE_COUNT)
        {
            remember(editor.set_language(static_cast<tactik::code_language>(index)));
            return;
        }
        constexpr auto argument =
            static_cast<tactik::code_token_kind>(TKUI_CODE_TOKEN_CUSTOM_FIRST + 1);
        const tactik::code_syntax_rule rules[] = {
            { TKUI_CODE_SYNTAX_WORD, TKUI_CODE_TOKEN_CUSTOM_FIRST, "FrameStats", nullptr, 0, 0 },
            { TKUI_CODE_SYNTAX_WORD, argument, "frames", nullptr, 0, 0 },
            { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_COMMENT, "//", nullptr, 0, 0 },
            { TKUI_CODE_SYNTAX_LINE, TKUI_CODE_TOKEN_DIRECTIVE, "#", nullptr, 0, 0 },
            { TKUI_CODE_SYNTAX_REGION, TKUI_CODE_TOKEN_STRING, "\"", "\"", 0, '\\' },
            { TKUI_CODE_SYNTAX_NUMBER, TKUI_CODE_TOKEN_NUMBER, nullptr, nullptr, 0, 0 }
        };
        const tactik::code_token_style_entry styles[] = {
            { TKUI_CODE_TOKEN_CUSTOM_FIRST,
              TKUI_CODE_TOKEN_TYPE,
              TKUI_CODE_TOKEN_STYLE_BOLD,
              { 0, 1, 0 } },
            { argument, TKUI_CODE_TOKEN_KEYWORD, TKUI_CODE_TOKEN_STYLE_ITALIC, { 0, 0, 1 } }
        };
        remember(editor.set_editing_rules(nullptr));
        remember(editor.set_token_styles(styles, sizeof(styles) / sizeof(styles[0])));
        remember(editor.set_syntax_rules(rules, sizeof(rules) / sizeof(rules[0])));
    }

    /**
     * @brief Synchronizes the view mode checkbox and the availability of the replacement operation.
     * @return Nothing is returned, selection and search remain available.
     */
    void update_read_only() noexcept
    {
        remember(editor.set_read_only(read_only.is_checked()));
        const bool locked = editor.read_only();
        remember(read_only.checked(locked).status());
        remember(replace_all.enabled(!locked).status());
        remember(message.text(locked ? L"Read only: select, copy and search" : L"Editing enabled")
                     .status());
    }

    /**
     * @brief It handles keystroke commands, editor field clicks, and text modification.
     * @param event Borrowed editor event, valid until exit from the call.
     * @return Does not return anything, refreshes the page according to the event type.
     */
    void editor_event(tactik::event &event) noexcept
    {
        switch (event.type())
        {
            case tactik::event_types::code_cursor_moved:
                refresh_position();
                show_diagnostic(editor.document_view().selection(0).caret);
                break;
            case tactik::event_types::code_hover:
                show_diagnostic(editor.hover());
                break;
            case tactik::event_types::code_find:
                remember(search.focus().select_all().status());
                break;
            case tactik::event_types::code_replace:
                remember(replacement.focus().select_all().status());
                break;
            case tactik::event_types::code_gutter_click:
                if (editor.gutter() == TKUI_CODE_GUTTER_MARKER && event.value() >= 0)
                {
                    toggle_breakpoint(static_cast<size_t>(event.value()));
                }
                break;
            case tactik::event_types::change:
                remember(title.text(L"frame_time.cpp  •").status());
                remember(message.text(L"Document edited").status());
                break;
            case tactik::event_types::code_save:
                remember(message.text(L"Save requested for frame_time.cpp").status());
                break;
            default:
                break;
        }
    }

    /**
     * @brief Routes the search bar, read mode, and language selection notifications.
     * @param event Borrowing tab widget event, not saved.
     * @return Does not return anything, only performs actions for the given source.
     */
    void handle(tactik::event &event) noexcept
    {
        const auto source = event.source().id();
        if (source == editor.id())
        {
            editor_event(event);
        }
        else if (event.type() == TKUI_CHANGE)
        {
            if (source == language.id())
            {
                select_language();
            }
            else if (source == read_only.id())
            {
                update_read_only();
            }
            else if (source == whitespace.id())
            {
                remember(editor.set_guides(true, whitespace.is_checked()));
            }
            else if (source == search.id() || source == regex.id())
            {
                query(search_action::count);
            }
        }
        else if (source == find_next.id() && event.type() == TKUI_CLICK)
        {
            query(search_action::next);
        }
        else if (source == search.id() && event.type() == TKUI_EDITING_FINISHED &&
                 event.value() == TKUI_EDIT_FINISH_ENTER)
        {
            query(search_action::next);
        }
        else if (source == replace_all.id() && event.type() == TKUI_CLICK)
        {
            query(search_action::replace);
        }
    }

#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
    /**
     * @brief Checks the search, schema and read mode, includes space markers for frame check.
     * @param custom true selects the demo scheme, false saves C++.
     * @return true on success, returns focus to the editor to check the frame.
     */
    bool smoke(bool custom) noexcept
    {
        if (custom)
        {
            remember(language.current_index(TKUI_CODE_LANGUAGE_COUNT).status());
        }
        size_t matches = 0;
        if (!editor.document_view().count_matches("frames", 0, matches) || matches < 2)
        {
            return false;
        }
        read_only.checked();
        update_read_only();
        const bool locked = editor.read_only() && !replace_all.is_enabled();
        read_only.checked(false);
        update_read_only();
        whitespace.checked();
        remember(editor.set_guides(true, whitespace.is_checked()));
        editor.focus();
        return result == TKUI_OK && locked && !editor.read_only() && replace_all.is_enabled();
    }
#endif
};

/**
 * @brief Builds a file editing tab with search and diagnostics using C++14.
 * @param page Borrowed window container with available width and height.
 * @param state The tab state, lives at a stable address until the window is destroyed.
 * @return true when creating all items and registering handlers, otherwise false.
 */
inline bool build_code(tactik::widget page, code_page &state)
{
    constexpr int fill = tactik::sizes::fill;
    auto header = page.row_layout().width(fill).height(36).gap(8);
    state.title = header.label(L"frame_time.cpp").width(fill);
    tactik::style heading{};
    heading.override_mask = tactik::style_flags::font_size;
    heading.font_size = 20;
    state.title.style(heading);
    state.language = header.combo_box().width(150);
    // The order of the paragraphs corresponds to the list of built-in languages.
    const wchar_t *const languages[] = { L"C",          L"C++",  L"Python", L"JavaScript",
                                         L"TypeScript", L"Java", L"C#",     L"Go",
                                         L"Rust",       L"PHP",  L"Swift",  L"Kotlin",
                                         L"Ruby",       L"SQL",  L"Bash" };
    static_assert(sizeof(languages) / sizeof(languages[0]) == TKUI_CODE_LANGUAGE_COUNT,
                  "Provide a label for each built-in syntax preset");
    for (const auto *name : languages)
    {
        state.language.add_item(name);
    }
    state.remember(
        state.language.add_item(L"Custom").current_index(TKUI_CODE_LANGUAGE_CPP).status());
    state.whitespace = header.checkbox(L"Show whitespace").width(182);
    state.read_only = header.checkbox(L"Read only").width(116);

    auto search_row = page.row_layout().width(fill).height(38).gap(8);
    state.remember(search_row.label(L"Find").width(76).status());
    state.search = search_row.edit_line(L"frames").width(fill).max_length(256);
    state.regex = search_row.checkbox(L"RegEx").width(88);
    state.find_next = search_row.button(L"Find next").width(112);
    auto replace_row = page.row_layout().width(fill).height(38).gap(8);
    state.remember(replace_row.label(L"Replace").width(76).status());
    state.replacement = replace_row.edit_line(L"samples").width(fill).max_length(256);
    state.replace_all = replace_row.button(L"Replace all").width(112);
    state.editor = tactik::utf8::code_editor(page, demo_frame_source)
                       .width(fill)
                       .height(fill)
                       .minimum_size(0, 180)
                       .padding(6);
    state.remember(state.editor.set_guides(true, false));
    state.remember(state.editor.set_language(TKUI_CODE_LANGUAGE_CPP));
    auto footer = page.row_layout().width(fill).height(26).gap(8);
    state.message = footer.label(L"").width(fill);
    state.position = footer.label(L"").width(228).text_align(tactik::text_alignments::right);
    state.remember(
        page.label(
                L"Ctrl+Backspace/Delete: delete word    Ctrl+Shift+K: delete line    F8: problem")
            .width(fill)
            .height(28)
            .status());
    const tactik::widget controls[] = { state.editor,    state.language,    state.search,
                                        state.find_next, state.replace_all, state.regex,
                                        state.read_only, state.whitespace };
    /**
     * @brief Passes an event to the state of this tab.
     * @param event Borrowing notification of the current thread before exiting the call.
     * @return Does not return anything, causes the action of the corresponding element.
     */
    const auto handle = [&state](tactik::event &event) noexcept
    {
        state.handle(event);
    };
    for (const auto &control : controls)
    {
        state.remember(control.on_event(handle).status());
    }
    for (const tactik::widget &component : { header.as_widget(),
                                             search_row.as_widget(),
                                             replace_row.as_widget(),
                                             footer.as_widget(),
                                             state.title.as_widget(),
                                             state.replacement.as_widget(),
                                             state.message.as_widget(),
                                             state.position.as_widget() })
    {
        state.remember(component.status());
    }
    if (state.result == TKUI_OK)
    {
        state.annotate();
        state.refresh_position();
        state.query(code_page::search_action::count);
    }
    return state.result == TKUI_OK;
}

#if defined(TACTIK_EXAMPLE_SMOKE) && defined(TACTIK_DEMO_SDL)
/**
 * @brief Looks for the pixel of the directive color within the glyphs of the first token of the editor shown.
 * @param state Live tab of the current window after the first presentation.
 * @param surface The borrowed window surface in physical pixels or nullptr.
 * @param theme The active palette of the current frame application.
 * @param high_contrast true when displaying in high contrast system colors.
 * @return true when the glyph is displayed in the directive color, false when expected or error.
 */
inline bool code_smoke_pixels(const code_page &state,
                              SDL_Surface *surface,
                              const tactik::theme &theme,
                              bool high_contrast) noexcept
{
    tactik::pixel_rect first{}, last{};
    tactik::code_theme palette{};
    if (!surface || !state.editor.anchor(0, first) || !state.editor.anchor(8, last) ||
        tactik::make_code_theme(palette, theme, high_contrast) != TKUI_OK)
    {
        return false;
    }
    const auto color = palette.tokens[TKUI_CODE_TOKEN_DIRECTIVE].color;
    for (int y = first.y; y < first.y + first.height && y < surface->h; ++y)
    {
        for (int x = first.x + 1; x < last.x && x < surface->w; ++x)
        {
            Uint8 r, g, b, alpha;
            if (SDL_ReadSurfacePixel(surface, x, y, &r, &g, &b, &alpha) &&
                std::abs(int(r) - int((color >> 16) & 255)) <= 12 &&
                std::abs(int(g) - int((color >> 8) & 255)) <= 12 &&
                std::abs(int(b) - int(color & 255)) <= 12)
            {
                return true;
            }
        }
    }
    return false;
}
#endif
}
#endif
