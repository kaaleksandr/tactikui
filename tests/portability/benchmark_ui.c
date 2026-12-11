/** @file benchmark_ui.c @brief Repeatable SDL widget latency and process memory measurements. */
#define SDL_MAIN_HANDLED
#include "../../src/platform/tkui_sdl_app_internal.h"
#ifdef TACTIK_ACCESSIBILITY
#include "../../src/platform/tkui_sdl_accessibility.h"
#endif
#include <tactik/tkui_code_editor.h>
#include <tactik/tkui_utf8.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

enum
{
    SAMPLE_COUNT = 60,
    WARMUP_COUNT = 8,
    LIST_ROWS = 1000000,
    DOCUMENT_LINES = 50000
};

/** @brief Model and paint workload selected by the command line. */
typedef enum benchmark_kind
{
    BENCH_LIST,
    BENCH_EDITOR,
    BENCH_SPRITE_FULL,
    BENCH_SPRITE_PARTIAL,
    BENCH_EDITOR_ACCESSIBLE,
    BENCH_EDITOR_LINES,
    BENCH_EDITOR_LINES_ACCESSIBLE
} benchmark_kind;

/**
 * @brief Identifies workloads that time publication to an active accessibility client.
 * @param kind Workload selected by the command line.
 * @return Nonzero if the workload requires an accessibility client.
 */
static int uses_accessibility(benchmark_kind kind)
{
    return kind == BENCH_EDITOR_ACCESSIBLE || kind == BENCH_EDITOR_LINES_ACCESSIBLE;
}

/**
 * @brief Reports the virtual model size.
 * @param context Unused borrowed context, NULL is allowed.
 * @return Number of rows available to the virtual list.
 */
static int list_count(void *context)
{
    (void)context;
    return LIST_ROWS;
}

/**
 * @brief Gives a row its stable source ID.
 * @param index Zero-based virtual row index.
 * @param context Unused borrowed context, NULL is allowed.
 * @return Nonzero row ID.
 */
static tkui_list_view_item_id list_id(int index, void *context)
{
    (void)context;
    return (tkui_list_view_item_id)index + 1;
}

/**
 * @brief Finds a row by stable source ID without traversing the model.
 * @param id Source ID.
 * @param context Unused borrowed context, NULL is allowed.
 * @return Zero-based row index, or -1 if the ID is unknown.
 */
static int list_find(tkui_list_view_item_id id, void *context)
{
    (void)context;
    return id > 0 && id <= LIST_ROWS ? (int)(id - 1) : -1;
}

/**
 * @brief Formats a visible cell on demand using a reusable buffer.
 * @param index Zero-based virtual row index.
 * @param column Zero-based column index.
 * @param context Borrowed 80-byte buffer, not NULL.
 * @return Borrowed UTF-8 valid until the next cell callback.
 */
static const char *list_text(int index, int column, void *context)
{
    char *text = context;
    snprintf(text, 80, "Record %d / %d", index, column);
    return text;
}

/**
 * @brief Builds the control for the selected workload through the public widget API.
 * @param window Borrowed window with an active layout update, not NULL.
 * @param kind Workload to prepare.
 * @param buffer Borrowed list text buffer, kept alive by the caller.
 * @return Borrowed control, or NULL if preparation fails.
 */
static tkui_widget *prepare_scene(tkui_window *window, benchmark_kind kind, char *buffer)
{
    tkui_widget *root = tkui_window_root(window);
    tkui_widget *control = NULL;
    tkui_layout layout = tkui_layout_default();
    layout.width = TKUI_FILL;
    layout.height = TKUI_FILL;
    if (kind == BENCH_LIST)
    {
        const tkui_list_view_data_source_utf8 source = { buffer,    list_count, list_id, list_find,
                                                         list_text, NULL,       NULL,    NULL };
        control = tkui_list_view(root);
        if (!control || tkui_list_view_set_view(control, TKUI_LIST_VIEW_DETAILS) != TKUI_OK ||
            tkui_list_view_add_column_utf8(control, "Record", 180, TKUI_TEXT_LEFT) != TKUI_OK ||
            tkui_list_view_add_column_utf8(control, "Value", 180, TKUI_TEXT_LEFT) != TKUI_OK ||
            tkui_list_view_set_data_source_utf8(control, &source) != TKUI_OK)
        {
            return NULL;
        }
    }
    else if (kind == BENCH_EDITOR || kind == BENCH_EDITOR_LINES || uses_accessibility(kind))
    {
        const char line[] = "int result = first_value + second_value; /* sample line */\n";
        const size_t line_bytes = sizeof(line) - 1;
        char *document = malloc(DOCUMENT_LINES * line_bytes + 1);
        if (!document)
        {
            return NULL;
        }
        for (size_t line_index = 0; line_index < DOCUMENT_LINES; ++line_index)
        {
            memcpy(document + line_index * line_bytes, line, line_bytes);
        }
        document[DOCUMENT_LINES * line_bytes] = '\0';
        control = tkui_code_editor_utf8(root, document);
        free(document);
    }
    else
    {
        const tkui_sprite_theme theme = tkui_sprite_theme_classic(0);
        layout.height = 30;
        if (tkui_app_set_sprite_theme(window->state.app, &theme) != TKUI_OK)
        {
            return NULL;
        }
        for (int row = 0; row < 12; ++row)
        {
            tkui_widget *group = tkui_row_layout(root);
            tkui_widget *button = tkui_button_utf8(group, "Button");
            if (!group || !button || !tkui_checkbox_utf8(group, "Choice") ||
                !tkui_edit_line_utf8(group, "Text field") || !tkui_progress_bar(group, 45) ||
                tkui_set_layout(group, &layout) != TKUI_OK)
            {
                return NULL;
            }
            if (row == 0)
            {
                control = button;
            }
        }
        return control;
    }
    return control && tkui_set_layout(control, &layout) == TKUI_OK ? control : NULL;
}

/**
 * @brief Performs one update and presents the resulting SDL framebuffer.
 * @param window Borrowed live benchmark window, not NULL.
 * @param control Borrowed workload control, not NULL.
 * @param kind Workload to measure.
 * @param iteration Zero-based update number, including warmup frames.
 * @param accessibility_ticks Output counter ticks spent publishing accessibility, not NULL.
 * @return Nonzero on successful update and presentation.
 */
static int run_iteration(tkui_window *window,
                         tkui_widget *control,
                         benchmark_kind kind,
                         int iteration,
                         Uint64 *accessibility_ticks)
{
    *accessibility_ticks = 0;
    if (kind == BENCH_LIST)
    {
        if (tkui_list_view_ensure_visible(control, iteration * 6 + 28) != TKUI_OK)
        {
            return 0;
        }
    }
    else if (kind == BENCH_EDITOR || kind == BENCH_EDITOR_LINES || uses_accessibility(kind))
    {
        const tkui_code_document *document = tkui_code_editor_document(control);
        size_t first = tkui_code_document_line_start(document, DOCUMENT_LINES / 2);
        tkui_code_text_edit edit = { first, first + 1, iteration % 2 ? "i" : "I" };
        if (kind == BENCH_EDITOR_LINES || kind == BENCH_EDITOR_LINES_ACCESSIBLE)
        {
            /* Alternate inserting and removing a line without growing the fixture. */
            if (iteration % 2)
            {
                edit.text = "";
            }
            else
            {
                edit.last = first;
                edit.text = "\n";
            }
        }
        if (tkui_code_editor_apply_edits(
                control, &edit, 1, tkui_code_document_revision(document)) != TKUI_OK)
        {
            return 0;
        }
    }
    else
    {
        const tkui_core_rect *clip =
            kind == BENCH_SPRITE_PARTIAL ? &control->state.layout_bounds : NULL;
        if (tkui_sdl_canvas_invalidate(window->canvas, clip) != TKUI_SDL_OK)
        {
            return 0;
        }
    }
    if (tkui_sdl_canvas_render(window->canvas,
                               window->state.app->state.effective_theme.background,
                               tkui_sdl_app_text_draw,
                               window) != TKUI_SDL_OK)
    {
        return 0;
    }
#ifdef TACTIK_ACCESSIBILITY
    if (uses_accessibility(kind))
    {
        Uint64 start = SDL_GetPerformanceCounter();
        int published = tkui_accessibility_update(window);
        *accessibility_ticks = SDL_GetPerformanceCounter() - start;
        return published;
    }
#endif
    return 1;
}

/**
 * @brief Compares two latency samples for percentile reporting.
 * @param first Borrowed double value in milliseconds, not NULL.
 * @param second Borrowed double value in milliseconds, not NULL.
 * @return Negative, zero or positive according to duration order.
 */
static int compare_latency(const void *first, const void *second)
{
    double left = *(const double *)first;
    double right = *(const double *)second;
    return (left > right) - (left < right);
}

/**
 * @brief Reads peak process working set from the host operating system.
 * @return Peak resident memory in KiB, or zero when unavailable.
 */
static size_t peak_memory_kib(void)
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters;
    return K32GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters))
               ? counters.PeakWorkingSetSize / 1024
               : 0;
#else
    struct rusage usage;
    return getrusage(RUSAGE_SELF, &usage) == 0 ? (size_t)usage.ru_maxrss : 0;
#endif
}

/**
 * @brief Waits for an external UIA or AT-SPI client to activate the editor's provider.
 * @param window Borrowed visible benchmark window, not NULL, owned by the UI thread.
 * @return Nonzero if an active platform adapter requested a snapshot within 30 seconds.
 */
static int wait_for_accessibility(tkui_window *window)
{
#ifdef TACTIK_ACCESSIBILITY
    uint64_t deadline = SDL_GetTicks() + 30000;
    fputs("Waiting for a UI Automation or AT-SPI client to inspect Tactik UI benchmark.\n", stderr);
    do
    {
        SDL_PumpEvents();
        if (tkui_accessibility_update(window))
        {
            return 1;
        }
        SDL_Delay(20);
    }
    while (SDL_GetTicks() < deadline);
    fputs("No accessibility client activated the benchmark window.\n", stderr);
#else
    (void)window;
    fputs("The accessibility benchmark requires a build with AccessKit.\n", stderr);
#endif
    return 0;
}

/**
 * @brief Runs a warmed widget benchmark and reports latency and process memory as CSV.
 * @param argc Number of command-line arguments.
 * @param argv Borrowed argument strings. The first argument selects the workload.
 * @return Zero on success, one on an SDL error, or two on an unknown workload.
 */
int main(int argc, char **argv)
{
    const char *names[] = { "list",
                            "editor",
                            "sprite-full",
                            "sprite-partial",
                            "editor-accessible",
                            "editor-lines",
                            "editor-lines-accessible" };
    int kind = 0;
    while (argc == 2 && kind < (int)(sizeof(names) / sizeof(*names)) &&
           strcmp(argv[1], names[kind]))
    {
        ++kind;
    }
    if (argc != 2 || kind == (int)(sizeof(names) / sizeof(*names)))
    {
        fputs("Usage: benchmark_ui list|editor|sprite-full|sprite-partial|editor-accessible"
              "|editor-lines|editor-lines-accessible\n",
              stderr);
        return 2;
    }

    SDL_SetMainReady();
    tkui_app *app = tkui_app_create();
    tkui_window *window =
        app ? tkui_window_create_utf8(app, "Tactik UI benchmark", 800, 600) : NULL;
    double samples[SAMPLE_COUNT];
    double accessibility_samples[SAMPLE_COUNT];
    char buffer[80];
    int result = 1;
    if (window && tkui_window_begin_update(window) == TKUI_OK)
    {
        tkui_widget *control = prepare_scene(window, (benchmark_kind)kind, buffer);
        if (tkui_window_end_update(window) == TKUI_OK && control)
        {
            tkui_window_show(window);
            SDL_PumpEvents();
            const double milliseconds = 1000.0 / (double)SDL_GetPerformanceFrequency();
            result = uses_accessibility((benchmark_kind)kind) && !wait_for_accessibility(window);
            for (int index = 0; !result && index < WARMUP_COUNT + SAMPLE_COUNT; ++index)
            {
                Uint64 start = SDL_GetPerformanceCounter();
                Uint64 accessibility_ticks;
                if (!run_iteration(
                        window, control, (benchmark_kind)kind, index, &accessibility_ticks))
                {
                    result = 1;
                    break;
                }
                if (index >= WARMUP_COUNT)
                {
                    samples[index - WARMUP_COUNT] =
                        (SDL_GetPerformanceCounter() - start) * milliseconds;
                    accessibility_samples[index - WARMUP_COUNT] =
                        accessibility_ticks * milliseconds;
                }
            }
            if (!result)
            {
                qsort(samples, SAMPLE_COUNT, sizeof(*samples), compare_latency);
                puts("workload,samples,width_px,height_px,p50_ms,p95_ms,peak_kib");
                printf("%s,%d,%d,%d,%.3f,%.3f,%zu\n",
                       names[kind],
                       SAMPLE_COUNT,
                       window->size.pixel_width,
                       window->size.pixel_height,
                       (samples[SAMPLE_COUNT / 2 - 1] + samples[SAMPLE_COUNT / 2]) / 2.0,
                       samples[(SAMPLE_COUNT * 95 + 99) / 100 - 1],
                       peak_memory_kib());
                if (uses_accessibility((benchmark_kind)kind))
                {
                    qsort(accessibility_samples,
                          SAMPLE_COUNT,
                          sizeof(*accessibility_samples),
                          compare_latency);
                    fprintf(stderr,
                            "Accessibility publication (ms): p50 %.3f, p95 %.3f\n",
                            (accessibility_samples[SAMPLE_COUNT / 2 - 1] +
                             accessibility_samples[SAMPLE_COUNT / 2]) /
                                2.0,
                            accessibility_samples[(SAMPLE_COUNT * 95 + 99) / 100 - 1]);
                }
            }
        }
    }
    if (result)
    {
        fprintf(stderr,
                "Benchmark failed: Tactik UI status %d, SDL: %s\n",
                app ? (int)tkui_app_last_status(app) : -1,
                SDL_GetError());
    }
    tkui_app_destroy(app);
    return result;
}
