/**
 * @file
 * @brief Slider scales, deferred selection and ProgressBar modes in the C99 gallery.
 */
#ifndef TACTIK_DEMO_SLIDER_VIEW_H
#define TACTIK_DEMO_SLIDER_VIEW_H

/** @brief UTF-8 captions place doubled memory volumes at equal distances. */
static const tkui_slider_tick_utf8 demo_memory_ticks[] = {
    { 0, "4 MB" },   { 1, "8 MB" },   { 2, "16 MB" },  { 3, "32 MB" },  { 4, "64 MB" },
    { 5, "128 MB" }, { 6, "256 MB" }, { 7, "512 MB" }, { 8, "1 GB" },   { 9, "2 GB" },
    { 10, "4 GB" },  { 11, "8 GB" },  { 12, "16 GB" }, { 13, "32 GB" }, { 14, "64 GB" }
};

/**
 * @brief Displays memory, labeled scale values, preview and drag counters.
 * @param view Non-null, caller-owned state of the demo window.
 * @return No value returned; updates the status captions and the progress bar.
 */
static void demo_slider_refresh_status(demo_view *view)
{
    char memory[32];
    char message[192];
    int value = tkui_get_value(view->slider_samples[DEMO_SLIDER_MEMORY]);

    tkui_slider_get_tick_label_utf8(view->slider_samples[DEMO_SLIDER_MEMORY], value, memory, 32);
    demo_utf8_format(message,
                     sizeof(message) / sizeof(message[0]),
                     "Memory: %s   |   Above: %d   Below: %d   Both: %d   Snap: %d   Disabled: %d"
                     "   Labels: %d",
                     memory,
                     tkui_get_value(view->slider_samples[0]),
                     tkui_get_value(view->slider_samples[1]),
                     tkui_get_value(view->slider_samples[2]),
                     tkui_get_value(view->slider_samples[3]),
                     tkui_get_value(view->slider_samples[5]),
                     tkui_get_value(view->slider_samples[DEMO_SLIDER_LABELED]));
    demo_remember_status(view, tkui_set_text_utf8(view->slider_status, message));

    /* The progress follows the accepted number, and the caption separately shows the moving runner. */
    value = tkui_get_value(view->slider_deferred);
    demo_utf8_format(
        message,
        sizeof(message) / sizeof(message[0]),
        "Value: %d   Preview: %d   %s   |   Drag start / move / end: %u / %u / %u   %s",
        value,
        tkui_slider_get_position(view->slider_deferred),
        tkui_slider_get_dragging(view->slider_deferred) ? "Dragging" : "Idle",
        view->slider_drag_starts,
        view->slider_drag_deltas,
        view->slider_drag_completions,
        view->slider_drag_cancelled ? "Cancelled" : "");
    demo_remember_status(view, tkui_set_text_utf8(view->slider_deferred_status, message));
    tkui_set_value(view->slider_progress, value);
}

/**
 * @brief Shows the change of numbers and the drag life cycle of the deferred sample.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_slider_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;

    if (event->source == view->slider_deferred)
    {
        if (event->type == TKUI_SLIDER_DRAG_STARTED)
        {
            ++view->slider_drag_starts;
            view->slider_drag_cancelled = 0;
        }
        else if (event->type == TKUI_SLIDER_DRAG_DELTA)
        {
            ++view->slider_drag_deltas;
        }
        else if (event->type == TKUI_SLIDER_DRAG_COMPLETED)
        {
            ++view->slider_drag_completions;
            view->slider_drag_cancelled = event->cancel;
        }
    }
    if (event->type == TKUI_CHANGE || event->type == TKUI_SLIDER_DRAG_STARTED ||
        event->type == TKUI_SLIDER_DRAG_DELTA || event->type == TKUI_SLIDER_DRAG_COMPLETED)
    {
        demo_slider_refresh_status(view);
    }
}

/**
 * @brief Creates a reverse scale with the number being accepted when the mouse is released.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_slider_deferred_create(demo_view *view, tkui_widget *parent)
{
    tkui_widget *widget;
    widget = tkui_slider(parent, 60);
    demo_remember_status(view, tkui_slider_set_steps(widget, 5, 20));
    demo_remember_status(view, tkui_slider_set_tracking(widget, 0));
    demo_remember_status(view, tkui_slider_set_reversed(widget, 1));
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(widget,
                              "The value commits on release; the preview follows the pointer.\n"
                              "Left / Page Down increase, Right / Page Up decrease.\n"
                              "Home / End keep their numeric limits. Escape cancels the drag."));
    return demo_layout(view, widget, TKUI_FILL, 34, 0, 0);
}

/**
 * @brief Creates a bar with a percentage, your own text or a moving waiting indicator.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param value Starting number in the range 0..100; the value is limited to the range.
 * @param mode Some progress or a clear standstill.
 * @param text Optional UTF-8 string; NULL selects automatic caption, the string is copied.
 * @param enabled A non-zero value allows the component to run and animate.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_slider_progress_create(demo_view *view,
                                                tkui_widget *parent,
                                                int value,
                                                tkui_progress_mode mode,
                                                const char *text,
                                                int enabled)
{
    tkui_widget *widget;
    widget = tkui_progress_bar(parent, value);
    demo_remember_status(view, tkui_progress_bar_set_mode(widget, mode));
    demo_remember_status(view, tkui_progress_bar_set_show_text(widget, 1));
    /* Set an arbitrary caption of the indicator. */
    if (text != NULL)
    {
        demo_remember_status(view, tkui_set_text_utf8(widget, text));
    }
    tkui_set_enabled(widget, enabled);
    return demo_layout(view, widget, TKUI_FILL, 28, 0, 0);
}

/**
 * @brief Creates a linear slider with settings via the demo language API.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @param index Sample index from zero to DEMO_SLIDER_COUNT - 1 inclusive.
 * @param placement Position of the divisions relative to the horizontal scale.
 * @param snap A non-zero value includes the slider binding to divisions.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_slider_regular_create(
    demo_view *view, tkui_widget *parent, int index, tkui_slider_tick_placement placement, int snap)
{
    tkui_widget *widget;
    widget = tkui_slider(parent, 60);
    demo_remember_status(view, tkui_set_range(widget, 0, 100));
    demo_remember_status(view, tkui_slider_set_steps(widget, 5, 20));
    demo_remember_status(view, tkui_slider_set_tick_placement(widget, placement));
    demo_remember_status(view, tkui_slider_set_tick_interval(widget, 10));
    demo_remember_status(view, tkui_slider_set_snap_to_ticks(widget, snap));
    view->slider_samples[index] = demo_layout(view, widget, TKUI_FILL, 46, 0, 0);
    /* The tooltip describes the custom mode of the sample regardless of its location on the page. */
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(widget,
                              snap ? "Arrow keys: 5. Page keys: 20. Home/End: limits.\n"
                                     "User input snaps to 10-unit ticks."
                                   : "Arrow keys: 5. Page keys: 20. Home/End: limits."));
    return widget;
}

/**
 * @brief Creates a vertical memory selection with copied captions like in VMware.
 * @param view Non-null, caller-owned state of the demo window.
 * @param parent Parent container; not NULL, ownership remains with the application.
 * @return Borrowed application component; NULL if creation or configuration fails.
 */
static tkui_widget *demo_slider_memory_create(demo_view *view, tkui_widget *parent)
{
    /* The range stores the step number; the memory size specifies the caption, not the Slider value. */
    tkui_widget *widget;
    widget = tkui_slider(parent, 10);
    demo_remember_status(view, tkui_set_range(widget, 0, 14));
    demo_remember_status(view, tkui_slider_set_steps(widget, 1, 3));
    demo_remember_status(view, tkui_slider_set_orientation(widget, TKUI_VERTICAL));
    demo_remember_status(view, tkui_slider_set_tick_placement(widget, TKUI_SLIDER_TICKS_BEFORE));
    demo_remember_status(view, tkui_slider_set_snap_to_ticks(widget, 1));
    demo_remember_status(view, tkui_slider_set_ticks_utf8(widget, demo_memory_ticks, 15));
    view->slider_samples[DEMO_SLIDER_MEMORY] =
        demo_layout(view, widget, TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(
        view,
        tkui_set_tooltip_utf8(widget,
                              "Virtual machine memory: 4 MB to 64 GB.\n"
                              "Each tick doubles memory. Up increases; Down decreases."));
    return widget;
}

/**
 * @brief Places horizontal and vertical scales with markers and progress bars.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return The value is not returned; creates samples and enables the update of their state.
 */
static void demo_build_slider_page(demo_view *view, tkui_widget *page)
{
    static const char *const captions[] = {
        "Ticks above", "Ticks below", "Ticks on both sides", "Snap to ticks (10)"
    };
    static const tkui_slider_tick_placement placements[] = { TKUI_SLIDER_TICKS_BEFORE,
                                                             TKUI_SLIDER_TICKS_AFTER,
                                                             TKUI_SLIDER_TICKS_BOTH,
                                                             TKUI_SLIDER_TICKS_AFTER };
    /* The same captions allow comparison of the horizontal and disabled vertical scales. */
    static const tkui_slider_tick_utf8 numeric_ticks[] = {
        { 0, "0" }, { 25, "25" }, { 50, "50" }, { 75, "75" }, { 100, "100" }
    };
    tkui_widget *row;
    tkui_widget *panel;
    tkui_widget *field;
    tkui_widget *widget;
    tkui_style_utf8 style;
    int index;

    demo_font(
        view, demo_label_utf8(view, page, "Slider: ticks and vertical scales", TKUI_FILL, 28), 22);
    demo_appearance_add(view,
                        demo_label_utf8(view,
                                        page,
                                        "Choose a numeric value or a memory size. "
                                        "Vertical scales increase from bottom to top.",
                                        TKUI_FILL,
                                        32),
                        DEMO_MUTED);

    /* The height in the DIP holds five horizontal samples, including a string of numeric labels. */
    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 448, 0, 14);
    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(row), 204, TKUI_FILL, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, panel, "Virtual machine memory", TKUI_FILL, 22);
    demo_slider_memory_create(view, panel);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(row), 114, TKUI_FILL, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, panel, "Disabled", TKUI_FILL, 22);
    widget = demo_slider_regular_create(view, panel, 5, TKUI_SLIDER_TICKS_BEFORE, 0);
    demo_layout(view, widget, TKUI_FILL, TKUI_FILL, 0, 0);
    demo_remember_status(view, tkui_slider_set_orientation(widget, TKUI_VERTICAL));
    demo_remember_status(view, tkui_slider_set_ticks_utf8(widget, numeric_ticks, 5));
    tkui_set_enabled(widget, 0);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(row), TKUI_FILL, TKUI_FILL, 12, 6), DEMO_PANEL);
    demo_label_utf8(view, panel, "Horizontal tick placement", TKUI_FILL, 22);
    for (index = 0; index < 4; ++index)
    {
        field = demo_field_utf8(view, panel, captions[index], TKUI_FILL);
        widget = demo_slider_regular_create(view, field, index, placements[index], index == 3);
        if (index == 2)
        {
            memset(&style, 0, sizeof(style));
            style.override_mask = TKUI_STYLE_RADIUS | TKUI_STYLE_PADDING | TKUI_STYLE_FONT_SIZE;
            style.radius = 5;
            style.padding = 4;
            style.font_size = 16;
            demo_remember_status(view, tkui_set_style_utf8(widget, &style));
        }
    }
    field = demo_field_utf8(view, panel, "Horizontal labels", TKUI_FILL);
    widget =
        demo_slider_regular_create(view, field, DEMO_SLIDER_LABELED, TKUI_SLIDER_TICKS_AFTER, 0);
    demo_remember_status(view, tkui_slider_set_ticks_utf8(widget, numeric_ticks, 5));
    /* The extra height keeps space for a full caption line below the indents. */
    demo_layout(view, widget, TKUI_FILL, 56, 0, 0);

    view->slider_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 28), DEMO_MUTED);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 110, 12, 4), DEMO_PANEL);
    demo_label_utf8(
        view, panel, "Commit on release, reversed direction (Escape cancels)", TKUI_FILL, 20);
    view->slider_deferred = demo_slider_deferred_create(view, panel);
    view->slider_deferred_status =
        demo_appearance_add(view, demo_label_utf8(view, panel, "", TKUI_FILL, 24), DEMO_MUTED);

    panel = demo_appearance_add(
        view, demo_layout(view, tkui_row_layout(page), TKUI_FILL, 80, 12, 12), DEMO_PANEL);
    field = demo_field_utf8(view, panel, "Accepted value", TKUI_FILL);
    view->slider_progress =
        demo_slider_progress_create(view, field, 60, TKUI_PROGRESS_DETERMINATE, NULL, 1);
    field = demo_field_utf8(view, panel, "Custom text", TKUI_FILL);
    demo_slider_progress_create(view, field, 65, TKUI_PROGRESS_DETERMINATE, "Uploading report", 1);
    field = demo_field_utf8(view, panel, "Busy", TKUI_FILL);
    demo_slider_progress_create(view, field, 0, TKUI_PROGRESS_INDETERMINATE, NULL, 1);
    field = demo_field_utf8(view, panel, "Disabled progress", TKUI_FILL);
    demo_slider_progress_create(view, field, 35, TKUI_PROGRESS_DETERMINATE, NULL, 0);

    for (index = 0; index < DEMO_SLIDER_COUNT; ++index)
    {
        demo_remember_status(
            view,
            tkui_on_event_utf8(view->slider_samples[index], demo_slider_page_event, view, NULL));
    }
    demo_remember_status(
        view, tkui_on_event_utf8(view->slider_deferred, demo_slider_page_event, view, NULL));
    demo_slider_refresh_status(view);
}

#endif
