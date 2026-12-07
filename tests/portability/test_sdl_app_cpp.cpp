/** @file test_sdl_app_cpp.cpp @brief A public SDL app/window C ABI from the regular C++14 main. */
#include <tactik/tui.h>
#include <tactik/tui.hpp>
#include <tactik/tkui_utf8.h>
#include <cstring>
#include <cwchar>
#include <tactik/tkui_utf8.hpp>
#include "../cpp_utf8_window_checks.h"

/**
 * @brief Cancels classic CLOSE to check the C++14 window owner is saved.
 * @param event Borrowing event before return; not NULL.
 * @param context Borrowed int counter on check_classic_cpp stack; not NULL.
 * @return Returns nothing; CLOSE is cancelled, other notifications are skipped.
 */
static void cancel_cpp_close(tkui_event *event, void *context)
{
    if (event->type == TKUI_CLOSE)
    {
        event->cancel = 1;
        ++*(int *)context;
    }
}

#ifdef TACTIK_SDL_APP_TEXT
/**
 * @brief Tests document reading, navigation and text conversion through C++14.
 * @param parent A live UI thread container, takes ownership of the created editor.
 * @return true when saving search semantics, batch replacements, diagnostics, and settings.
 */
static bool check_code_editor(tactik::widget parent)
{
    auto editor = tactik::utf8::code_editor(parent, u8"код\nкод");
    const auto document = editor.document_view();
    // An empty reference does not own the document, Unicode reads bytes and grapheme.
    size_t matches = 0, first = 0, last = 0, byte = 0;
    tkui_code_position_utf16 position{};
    if (!document || tactik::code_editor().document_view() || document.line_count() != 2 ||
        document.length() != 13 || document.line_start(1) != 7 || document.line_end(0) != 6 ||
        document.line_at(9) != 1 || document.column(9) != 1 || document.offset(1, 1) != 9 ||
        document.to_utf16(9, position) != TKUI_OK || position.line != 1 ||
        position.character != 1 || document.from_utf16(position, byte) != TKUI_OK || byte != 9 ||
        !document.count_matches(u8"код", 0, matches) || matches != 2 ||
        document.search(u8"код", 0, 7, first, last) != 1 || first != 7 || last != 13 ||
        document.count_matches("(", TKUI_CODE_SEARCH_REGEX, matches) || matches != 2)
    {
        return false;
    }
    const tkui_code_binding binding = { TKUI_CODE_KEY_F3, 0, TKUI_CODE_ACTION_FIND, 0 };
    if (!editor || editor.find(editor.id()).get() != editor.get() ||
        editor.find<tactik::code_editor>(editor.id()).get() != editor.get() ||
        editor.set_theme(nullptr) != TKUI_OK || editor.set_guides(true, false) != TKUI_OK ||
        editor.set_parser(tkui_code_syntax_preset(TKUI_CODE_LANGUAGE_CPP)) != TKUI_OK ||
        editor.set_language(TKUI_CODE_LANGUAGE_CPP) != TKUI_OK ||
        editor.set_language(TKUI_CODE_LANGUAGE_COUNT) != TKUI_ERROR_ARGUMENT ||
        editor.set_editing_rules(nullptr) != TKUI_OK || editor.set_keymap(&binding, 1) != TKUI_OK ||
        editor.read_only() || editor.set_read_only(true) != TKUI_OK || !editor.read_only() ||
        editor.set_read_only(false) != TKUI_OK || editor.read_only() ||
        tactik::code_editor().set_read_only(true) != TKUI_ERROR_ARGUMENT ||
        tactik::code_editor().read_only() || editor.set_keymap(nullptr, 1) != TKUI_ERROR_ARGUMENT ||
        editor.set_keymap(nullptr, 0) != TKUI_OK)
    {
        return false;
    }

    /* The copied caption lives independently of the user buffer being modified. */
    char caption[] = "note";
    const tkui_code_annotation marker = { TKUI_CODE_ANNOTATION_MARKER, 0, 0, caption, 0 };
    size_t count = 0;
    if (editor.set_annotations(&marker, 1) != TKUI_OK)
    {
        return false;
    }
    caption[0] = 'N';
    const auto *annotations = editor.annotations(count);
    if (count != 1 || !annotations || !annotations[0].text ||
        std::strcmp(annotations[0].text, "note") != 0 ||
        editor.set_annotations(nullptr, 0) != TKUI_OK || editor.annotations(count) || count != 0)
    {
        return false;
    }

    /* Search and selection positions are measured in bytes, including multibyte Cyrillic. */
    if (editor.find(u8"КОД", TKUI_CODE_SEARCH_IGNORE_CASE) != 1 ||
        document.selection(0).caret != sizeof(u8"код") - 1 || editor.find("missing", 0) != 0 ||
        editor.find("(", TKUI_CODE_SEARCH_REGEX) != -1 ||
        editor.replace_all(u8"код", "x", 0, count) != TKUI_OK || count != 2)
    {
        return false;
    }
    /* External revisions use the revision received before the parsing of the text. */
    const uint64_t revision = document.revision();
    const tkui_code_text_edit edits[] = { { 2, 3, "b" }, { 0, 1, "a" } };
    if (editor.apply_edits(edits, 2, revision) != TKUI_OK ||
        editor.apply_edits(edits, 2, revision) != TKUI_ERROR_VALIDATION ||
        editor.apply_edits(nullptr, 0) != TKUI_OK ||
        tactik::code_editor().apply_edits(nullptr, 0) != TKUI_ERROR_ARGUMENT)
    {
        return false;
    }
    /* Diagnostics are stored separately from markers and are accessible through a typed envelope. */
    const tkui_code_diagnostic diagnostic = { 2,         3,         TKUI_CODE_DIAGNOSTIC_WARNING,
                                              "message", "checker", "W1" };
    if (editor.set_diagnostics(&diagnostic, 1) != TKUI_OK || !editor.diagnostics(count) ||
        count != 1 || !editor.diagnostic_at(2) || editor.diagnostic_at(3) ||
        editor.goto_diagnostic() != 1 || document.selection(0).caret != 2 ||
        editor.goto_diagnostic(true) != 1 || editor.set_diagnostics(nullptr, 0) != TKUI_OK ||
        editor.goto_diagnostic() != 0 || tactik::code_editor().goto_diagnostic() != -1 ||
        editor.goto_bracket() != 0 || tactik::code_editor().goto_bracket() != -1 ||
        editor.fold_at_caret(TKUI_CODE_ACTION_UNFOLD) != TKUI_OK ||
        editor.fold_all(false) != TKUI_OK ||
        editor.fold_at_caret(TKUI_CODE_ACTION_COPY) != TKUI_ERROR_ARGUMENT)
    {
        return false;
    }
    /* Input modes are available through a typed wrapper and are related to a single widget. */
    if (editor.overwrite() || editor.set_overwrite(true) != TKUI_OK || !editor.overwrite() ||
        editor.set_overwrite(false) != TKUI_OK || editor.overwrite() || !editor.paste_spread() ||
        editor.set_paste_spread(false) != TKUI_OK || editor.paste_spread() ||
        editor.set_paste_spread(true) != TKUI_OK || !editor.paste_spread())
    {
        return false;
    }
    /* The custom category does not require an increase in the array of built-in theme colors. */
    const tkui_code_token_style_entry token_style = {
        TKUI_CODE_TOKEN_CUSTOM_FIRST, TKUI_CODE_TOKEN_TYPE, TKUI_CODE_TOKEN_STYLE_BOLD, { 0, 1, 0 }
    };
    if (editor.set_token_styles(&token_style, 1) != TKUI_OK ||
        editor.set_token_styles(nullptr, 1) != TKUI_ERROR_ARGUMENT ||
        editor.set_token_styles(nullptr, 0) != TKUI_OK ||
        tactik::code_editor().set_token_styles(nullptr, 0) != TKUI_ERROR_ARGUMENT)
    {
        return false;
    }
    char result[16] = {};
    tkui_pixel_rect rect = {};
    if (editor.command(TKUI_CODE_DOC_HOME) != TKUI_OK ||
        editor.command(TKUI_CODE_SELECT_NEXT_OCCURRENCE) != TKUI_OK ||
        editor.command(TKUI_CODE_SELECT_ALL_OCCURRENCES) != TKUI_OK ||
        editor.command(TKUI_CODE_DELETE_WORD_RIGHT) != TKUI_OK ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        editor.command(static_cast<tkui_code_command>(1000)) != TKUI_ERROR_ARGUMENT ||
        tactik::code_editor().command(TKUI_CODE_DELETE_LINES) != TKUI_ERROR_ARGUMENT)
    {
        return false;
    }
    /* The string commands use the common API and save the text after the merger is unmerged. */
    if (editor.command(TKUI_CODE_SELECT_ALL) != TKUI_OK ||
        editor.command(TKUI_CODE_JOIN_LINES) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 3 || std::strcmp(result, "a b") != 0 ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        editor.command(TKUI_CODE_SELECT_ALL) != TKUI_OK ||
        editor.command(TKUI_CODE_CURSORS_AT_LINE_ENDS) != TKUI_OK ||
        document.selection_count() != 2 || editor.command(TKUI_CODE_DOC_HOME) != TKUI_OK ||
        editor.command(TKUI_CODE_MOVE_LINES_DOWN) != TKUI_OK ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        editor.command(TKUI_CODE_COPY_LINES_UP) != TKUI_OK ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        editor.command(TKUI_CODE_TRIM_TRAILING_WHITESPACE) != TKUI_OK)
    {
        return false;
    }
    /* Both sorts are accessible through the typed wrap and are completely deleted. */
    if (editor.command(TKUI_CODE_SELECT_ALL) != TKUI_OK ||
        editor.command(TKUI_CODE_SORT_LINES_DESCENDING) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 3 || std::strcmp(result, "b\na") != 0 ||
        editor.command(TKUI_CODE_SORT_LINES_ASCENDING) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 3 || std::strcmp(result, "a\nb") != 0 ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK || editor.command(TKUI_CODE_UNDO) != TKUI_OK)
    {
        return false;
    }
    /* New commands are available through a common typed API with the same history. */
    if (editor.command(TKUI_CODE_REVERSE_LINES) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 3 || std::strcmp(result, "b\na") != 0 ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        tactik::utf8::set_text(editor, "a\na\nb") != TKUI_OK ||
        editor.command(TKUI_CODE_SELECT_ALL) != TKUI_OK ||
        editor.command(TKUI_CODE_DELETE_DUPLICATE_LINES) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 3 || std::strcmp(result, "a\nb") != 0)
    {
        return false;
    }
    /* The indentation conversion is available through C++14 and is completely deprecated. */
    if (tactik::utf8::set_text(editor, "\tx") != TKUI_OK ||
        editor.command(TKUI_CODE_INDENTATION_TO_SPACES) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 5 || std::memcmp(result, "    x", 5) != 0 ||
        editor.command(TKUI_CODE_INDENTATION_TO_TABS) != TKUI_OK ||
        document.read(0, result, sizeof(result)) != 2 || std::memcmp(result, "\tx", 2) != 0 ||
        editor.command(TKUI_CODE_UNDO) != TKUI_OK || editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        tactik::utf8::set_text(editor, "a\nb") != TKUI_OK)
    {
        return false;
    }
    /* Changing EOL through C++14 preserves content and undoes one step. */
    if (editor.command(TKUI_CODE_EOL_TO_CRLF) != TKUI_OK ||
        tkui_code_document_read(editor.document(), 0, result, sizeof(result)) != 4 ||
        std::memcmp(result, "a\r\nb", 4) != 0 || editor.command(TKUI_CODE_EOL_TO_LF) != TKUI_OK ||
        tkui_code_document_read(editor.document(), 0, result, sizeof(result)) != 3 ||
        std::memcmp(result, "a\nb", 3) != 0 || editor.command(TKUI_CODE_UNDO) != TKUI_OK ||
        tkui_code_document_read(editor.document(), 0, result, sizeof(result)) != 4 ||
        std::memcmp(result, "a\r\nb", 4) != 0 || editor.command(TKUI_CODE_UNDO) != TKUI_OK)
    {
        return false;
    }
    std::memset(result, 0, sizeof(result));
    return tkui_code_document_read(editor.document(), 0, result, sizeof(result)) == 3 &&
           std::strcmp(result, "a\nb") == 0 && editor.scroll(1, 0) == TKUI_OK &&
           editor.reveal_range(0, 1) == TKUI_OK &&
           editor.reveal_range(0, 3, TKUI_CODE_REVEAL_CENTER) == TKUI_OK &&
           editor.reveal_range(3, 0) == TKUI_ERROR_ARGUMENT &&
           tactik::code_editor().reveal_range(0, 0) == TKUI_ERROR_ARGUMENT &&
           editor.hover() == SIZE_MAX && editor.gutter() == TKUI_CODE_GUTTER_NONE &&
           !tactik::code_editor().anchor(0, rect);
}
#endif

/**
 * @brief Checks C++14 window, cancel close and typed text/button components.
 * @return 0 if correct factories/getters/placeholders/replacement, otherwise 1; RAII releases the tree.
 */
static int check_classic_cpp(void)
{
    const wchar_t original[] = L"\u0416\U0001F680";
    tactik::application app;
    if (!app)
    {
        return 1;
    }
    tactik::window window(app, original, 240, 160);
    wchar_t text[16];
    int cancelled = 0;
    if (!window || tkui_get_text(window.get(), text, 16) != std::wcslen(original) + 1 ||
        std::wcscmp(text, original))
    {
        return 1;
    }
    window.client_size(260, 180);
    const auto client = window.client_size();
    if (window.status() != TKUI_OK || client.width <= 0 || client.height <= 0)
    {
        return 1;
    }
    int min_width, min_height, max_width, max_height;
    window.size_limits(100, 80, 400, 300);
    if (window.status() != TKUI_OK ||
        window.get_size_limits(min_width, min_height, max_width, max_height) != TKUI_OK ||
        min_width != 100 || min_height != 80 || max_width != 400 || max_height != 300)
    {
        return 1;
    }
    window.begin_update().begin_update();
    if (window.status() != TKUI_OK)
    {
        return 1;
    }
    {
        /* Typed Menu and RAII UTF-8 snapshot do not require text/catalog or popup resources. */
        auto menu = window.root().menu();
        tkui_menu_item item = tkui_menu_item_default(), read;
        tactik::utf8::menu_snapshot snapshot;
        item.text = original;
        const int id = menu.add_item(item);
        if (!menu || id < 0 || menu.item_count() != 1 || menu.get_item(id, read) != TKUI_OK ||
            std::wcscmp(read.text, original) || menu.parent_item_id(id) != -1 ||
            tkui_menu_get_item_utf8(menu.get(), id, snapshot.get()) != TKUI_OK)
        {
            return 1;
        }
        menu.clear();
        if (window.root().context_menu(menu).status() != TKUI_OK ||
            window.root().context_menu().get() != menu.get() ||
            tkui_set_context_menu(window.root().get(), nullptr) != TKUI_OK)
        {
            return 1;
        }
        if (menu.status() != TKUI_OK || menu.item_count() != 0 || !snapshot.get()->item.text)
        {
            return 1;
        }
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (!check_code_editor(window.root()))
    {
        return 1;
    }
    auto label = window.root().label(original);
    auto edit = window.root().edit_line(L"ABC");
    auto button = window.root().button(original);
    auto toggle = window.root().toggle_button(original);
    auto repeat = window.root().repeat_button(original);
    auto link = window.root().hyperlink_button(original);
    auto switch_view = window.root().toggle_switch(original);
    auto bar_view = window.root().menu_bar();
    auto progress = window.root().progress_bar(35);
    auto progress_ring = window.root().progress_spinner(35);
    auto spinner = window.root().spinner();
    /* Typed PictureBox preserves mode and empty sizes through the same SDL C ABI. */
    auto picture = window.root().picture_box();
    int image_width = -1, image_height = -1;
    if (!picture || picture.size_mode(TKUI_PICTURE_FILL).clear_image().status() != TKUI_OK ||
        picture.size_mode() != TKUI_PICTURE_FILL ||
        picture.image_size(image_width, image_height) != TKUI_OK || image_width || image_height)
    {
        return 1;
    }
    /* Typed GifAnimation uses common playback without frames and without SDK timer. */
    auto animated = window.root().gif_animation();
    if (!animated ||
        animated.speed(25).stop().pause().clear_image().size_mode(TKUI_PICTURE_FILL).status() !=
            TKUI_OK ||
        animated.speed() != 25 || animated.frame_count() || animated.frame_index() != -1 ||
        animated.is_playing() || animated.requested_playback_state() != TKUI_ANIMATION_STOPPED ||
        animated.image_size(image_width, image_height) != TKUI_OK || image_width || image_height)
    {
        return 1;
    }
    auto slider = window.root().slider(35);
    /* The typed Slider uses the same SDL C ABI and common numerical properties. */
    if (!slider ||
        slider.range(-100, 100)
                .value(40)
                .steps(2, 20)
                .tracking(false)
                .reversed(true)
                .tick_placement(TKUI_SLIDER_TICKS_AFTER)
                .status() != TKUI_OK ||
        slider.value() != 40 || slider.position() != 40 || slider.single_step() != 2 ||
        slider.tracking() || !slider.reversed() || slider.dragging())
    {
        return 1;
    }
    /* The circular typed API links to the same SDL numeric state without font resources. */
    if (!progress_ring || !spinner ||
        progress_ring.range(-100, 100).value(40).stroke_width(3).status() != TKUI_OK ||
        progress_ring.value() != 40 || progress_ring.stroke_width() != 3 ||
        progress_ring.mode() != TKUI_PROGRESS_DETERMINATE ||
        spinner.mode() != TKUI_PROGRESS_INDETERMINATE ||
        spinner.mode(TKUI_PROGRESS_DETERMINATE).status() != TKUI_OK)
    {
        return 1;
    }
    /* Numerical typed methods use the same atomic properties as SDL ProgressBar. */
    if (!progress ||
        progress.range(-100, 100)
                .value(40)
                .show_text(true)
                .mode(TKUI_PROGRESS_INDETERMINATE)
                .status() != TKUI_OK ||
        progress.value() != 40 || !progress.show_text() ||
        progress.mode() != TKUI_PROGRESS_INDETERMINATE)
    {
        return 1;
    }
    tkui_menu_item bar_item = tkui_menu_item_default();
    bar_item.text = original;
    if (!bar_view || bar_view.add_item(bar_item) != 0 || bar_view.item_count() != 1)
    {
        return 1;
    }
    /* Typified properties check the same SDL ABI without a separate wrapper drawing. */
    if (!switch_view ||
        switch_view.is_on(true).on_content(original).off_content(L"").status() != TKUI_OK ||
        !switch_view.is_on() || switch_view.get_on_content(text, 16) != std::wcslen(original) + 1 ||
        std::wcscmp(text, original))
    {
        return 1;
    }
    if (!label || !edit || !button ||
        tkui_button_set_variant(button.get(), TKUI_BUTTON_SECONDARY) != TKUI_OK ||
        tkui_button_get_variant(button.get()) != TKUI_BUTTON_SECONDARY ||
        button.get_text(text, 16) != std::wcslen(original) + 1 || std::wcscmp(text, original))
    {
        return 1;
    }
    {
        /* Typed Button stores the missing model ID, without additional C++ owner. */
        const auto commands = window.root().menu();
        if (!commands || button.menu(commands).status() != TKUI_OK ||
            button.menu().get() != commands.get())
        {
            return 1;
        }
    }
    if (!toggle || toggle.three_state(true).state(TKUI_INDETERMINATE).status() != TKUI_OK ||
        !toggle.three_state() || toggle.state() != TKUI_INDETERMINATE || toggle.is_checked())
    {
        return 1;
    }
    toggle.checked(true);
    if (toggle.state() != TKUI_CHECKED || !toggle.is_checked())
    {
        return 1;
    }
    if (!repeat || repeat.initial_repeat_delay_ms(0).repeat_interval_ms(25).status() != TKUI_OK ||
        repeat.initial_repeat_delay_ms() != 0 || repeat.repeat_interval_ms() != 25)
    {
        return 1;
    }
    if (!link || link.get_text(text, 16) != std::wcslen(original) + 1 ||
        std::wcscmp(text, original) || tkui_button_get_variant(link.get()) != TKUI_BUTTON_SUBTLE)
    {
        return 1;
    }
    {
        /* Typified links use the common image API buttons without PictureBox dependencies. */
        int width = -1, height = -1;
        button.image_file(L"button-image-\u0416-\U0001F680.png")
            .image_extent(24, 12)
            .image_gap(9)
            .image_placement(TKUI_BUTTON_IMAGE_RIGHT);
        if (button.status() != TKUI_OK || button.image_size(width, height) != TKUI_OK ||
            width != 16 || height != 8 || button.get_image_extent(width, height) != TKUI_OK ||
            width != 24 || height != 12 || button.image_gap() != 9 ||
            button.image_placement() != TKUI_BUTTON_IMAGE_RIGHT)
        {
            return 1;
        }
        toggle.image_file(L"button-image.png");
        repeat.image_file(L"button-image.png");
        link.image_file(L"button-image.png");
        {
            /* The Resource method typed the wrapper is linked and preserves the check for the required name. */
            auto resource_button = window.root().button(L"Resource validation");
            if (!resource_button ||
                resource_button.image_resource(nullptr, nullptr).status() != TKUI_ERROR_ARGUMENT)
            {
                return 1;
            }
        }
        if (toggle.status() != TKUI_OK || repeat.status() != TKUI_OK || link.status() != TKUI_OK ||
            button.clear_image().status() != TKUI_OK ||
            button.image_size(width, height) != TKUI_OK || width || height)
        {
            return 1;
        }
    }
    edit.placeholder(original).select_all().replace_selection(original);
    if (edit.status() != TKUI_OK || edit.get_text(text, 16) != std::wcslen(original) + 1 ||
        std::wcscmp(text, original) ||
        edit.get_placeholder(text, 16) != std::wcslen(original) + 1 || std::wcscmp(text, original))
    {
        return 1;
    }
    edit.undo();
    if (edit.get_text(text, 16) != 4 || std::wcscmp(text, L"ABC"))
    {
        return 1;
    }
#endif
    window.end_update().end_update();
    if (window.status() != TKUI_OK)
    {
        return 1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    /* Typed show_menu uses the same C ABI; hidden owner does not create popup resources. */
    if (button.show_menu().status() != TKUI_OK || app.last_status() != TKUI_OK)
    {
        return 1;
    }
#endif
    window.update_layout();
    if (app.last_status() != TKUI_OK)
    {
        return 1;
    }
    if (tkui_on_event(window.get(), cancel_cpp_close, &cancelled, nullptr) != TKUI_OK)
    {
        return 1;
    }
    window.close();
    if (!window || cancelled != 1 ||
        tkui_on_event(window.get(), nullptr, nullptr, nullptr) != TKUI_OK)
    {
        return 1;
    }
    window.close();
    return window || window.status() != TKUI_OK ? 1 : 0;
}

/**
 * @brief Checks the UTF-8 C ABI and classic typed wrappers from the regular C++14 main.
 * @return 0 if C ABI/ownership is correct, otherwise 1; all resources are released before return.
 */
int main(void)
{
    tkui_app *app = tkui_app_create();
    tkui_window *window;
    int result = 0;
    if (!app)
    {
        return 1;
    }
    window = tkui_window_create_utf8(app, "C++14 \xd0\x96\xf0\x9f\x9a\x80", 160, 96);
    if (!window || !tkui_window_root(window) || tkui_app_last_status(app) != TKUI_OK)
    {
        result = 1;
    }
#ifdef TACTIK_SDL_APP_TEXT
    if (window)
    {
        const char expected[] = "C++14 A";
        char text[sizeof(expected)];
        tkui_widget *label = tkui_label_utf8(window, expected);
        if (!label || tkui_get_kind(label) != TKUI_LABEL ||
            tkui_get_text_utf8(label, text, sizeof(text)) != sizeof(expected) ||
            std::strcmp(text, expected) != 0 ||
            tkui_set_text_align(label, TKUI_TEXT_CENTER) != TKUI_OK)
        {
            result = 1;
        }
        if (tkui_set_text_utf8(label, "changed") != TKUI_OK ||
            tkui_get_text_utf8(label, text, sizeof(text)) != 8 || std::strcmp(text, "changed") != 0)
        {
            result = 1;
        }
        tkui_widget *edit = tkui_edit_line_utf8(window, expected);
        if (!edit || tkui_get_kind(edit) != TKUI_EDIT_LINE ||
            tkui_get_text_utf8(edit, text, sizeof(text)) != sizeof(expected) ||
            std::strcmp(text, expected) != 0 || tkui_edit_line_set_read_only(edit, 1) != TKUI_OK ||
            !tkui_edit_line_get_read_only(edit) ||
            tkui_edit_line_set_password(edit, 1) != TKUI_OK || !tkui_edit_line_get_password(edit) ||
            tkui_edit_line_get_max_length(edit) != 32767 ||
            tkui_edit_line_set_max_length(edit, 3) != TKUI_OK ||
            tkui_get_text_utf8(edit, text, sizeof(text)) != 4 || std::strcmp(text, "C++") != 0)
        {
            result = 1;
        }
    }
#endif
    tkui_window_destroy(window);
    if (tkui_window_root(window) != nullptr || tkui_app_run(app) != 0)
    {
        result = 1;
    }
    tkui_app_destroy(app);
    if (check_classic_cpp())
    {
        result = 1;
    }
    if (test_cpp_utf8_window())
    {
        result = 1;
    }
    return result;
}
