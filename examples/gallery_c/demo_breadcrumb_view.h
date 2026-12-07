/**
 * @file
 * @brief Navigation along the BreadcrumbBar path in the C99 gallery.
 */
#ifndef TACTIK_DEMO_BREADCRUMB_VIEW_H
#define TACTIK_DEMO_BREADCRUMB_VIEW_H

/** @brief UTF-8 hierarchy; the library copies captions, the data remains with the application. */
static const tkui_breadcrumb_item_utf8 demo_breadcrumb_items[] = {
    { "Home", NULL },      { "Projects", NULL },   { "Windows", NULL },
    { "Tactik UI", NULL }, { "Components", NULL }, { "BreadcrumbBar", NULL }
};

/**
 * @brief Synchronizes UTF-8 paths and displays the current page without wide conversions.
 * @param view Non-null, caller-owned state of the demo window.
 * @param count The number of elements in the array.
 * @return No return value.
 */
static void demo_breadcrumb_page_refresh(demo_view *view, int count)
{
    char text[160];

    demo_remember_status(
        view,
        tkui_breadcrumb_bar_set_items_utf8(view->breadcrumb_path, demo_breadcrumb_items, count));
    demo_remember_status(
        view,
        tkui_breadcrumb_bar_set_items_utf8(view->breadcrumb_compact, demo_breadcrumb_items, count));
    demo_utf8_format(text,
                     sizeof(text) / sizeof(text[0]),
                     "Current location: %s | %d path items. Select an ancestor to navigate.",
                     demo_breadcrumb_items[count - 1].text,
                     count);
    demo_remember_status(view, tkui_set_text_utf8(view->breadcrumb_status, text));
}

/**
 * @brief The application changes the path after selecting the ancestor and restores it by clicking the button.
 * @param event UTF-8 event of the current call; not NULL, belongs to the library and is not saved.
 * @param context Non-null scenario state borrowed for the duration of the call.
 * @return No return value.
 */
static void demo_breadcrumb_page_event(tkui_event_utf8 *event, void *context)
{
    demo_view *view = (demo_view *)context;
    int count;

    if (event->type == TKUI_BREADCRUMB_ITEM_CLICKED)
    {
        /* The number refers to the source path; after set_items the list of items will be different. */
        count = tkui_breadcrumb_bar_get_count(event->source);
        if (event->index >= 0 && event->index < count - 1)
        {
            demo_breadcrumb_page_refresh(view, event->index + 1);
        }
    }
    else if (event->type == TKUI_CLICK && event->source == view->breadcrumb_reset)
    {
        demo_breadcrumb_page_refresh(
            view, (int)(sizeof(demo_breadcrumb_items) / sizeof(demo_breadcrumb_items[0])));
    }
    else if (event->type == TKUI_CHANGE && event->source == view->breadcrumb_enabled)
    {
        tkui_set_enabled(view->breadcrumb_path, event->value);
        tkui_set_enabled(view->breadcrumb_compact, event->value);
    }
}

/**
 * @brief Creates a full path, a narrow strip with a dot, and a disabled sample with a style.
 * @param view Non-null, caller-owned state of the demo window.
 * @param page Page script component; not NULL, ownership remains with the application.
 * @return No return value.
 */
static void demo_build_breadcrumb_page(demo_view *view, tkui_widget *page)
{
    tkui_widget *card;
    tkui_widget *row;
    tkui_style_utf8 style;
    int count = (int)(sizeof(demo_breadcrumb_items) / sizeof(demo_breadcrumb_items[0]));

    demo_font(view,
              demo_label_utf8(view, page, "BreadcrumbBar: navigate a hierarchy", TKUI_FILL, 28),
              22);
    demo_appearance_add(
        view,
        demo_label_utf8(view,
                        page,
                        "Follow a location from its root to the current page. "
                        "Select an ancestor to return to it.\n"
                        "A narrow bar keeps the current location visible and puts earlier levels "
                        "in the ellipsis menu.",
                        TKUI_FILL,
                        44),
        DEMO_MUTED);

    card = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 100, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, card, "Full navigation path", TKUI_FILL, 22);
    view->breadcrumb_path = demo_layout(view, tkui_breadcrumb_bar(card), TKUI_FILL, 36, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->breadcrumb_path, "Breadcrumb path"));
    demo_remember_status(view,
                         tkui_set_tooltip_utf8(view->breadcrumb_path,
                                               "Select a path item to return to that location.\n"
                                               "Left / Right and Home / End move focus. "
                                               "Enter or Space opens the focused location."));

    card = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 108, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, card, "Compact path · hidden ancestors", TKUI_FILL, 22);
    row = demo_layout(view, tkui_row_layout(card), TKUI_FILL, 38, 0, 12);
    view->breadcrumb_compact = demo_layout(view, tkui_breadcrumb_bar(row), 260, 36, 4, 0);
    demo_remember_status(view, tkui_set_text_utf8(view->breadcrumb_compact, "Breadcrumb compact"));
    demo_appearance_add(
        view,
        demo_label_utf8(view, row, "Open … to choose an earlier level.", TKUI_FILL, 36),
        DEMO_MUTED);

    card = demo_appearance_add(
        view, demo_layout(view, tkui_column_layout(page), TKUI_FILL, 112, 12, 8), DEMO_PANEL);
    demo_label_utf8(view, card, "Disabled path · custom font, padding and radius", TKUI_FILL, 22);
    view->breadcrumb_disabled = demo_layout(view, tkui_breadcrumb_bar(card), TKUI_FILL, 40, 6, 0);
    demo_remember_status(
        view, tkui_set_text_utf8(view->breadcrumb_disabled, "Breadcrumb disabled styled"));
    memset(&style, 0, sizeof(style));
    style.override_mask = TKUI_STYLE_FONT_SIZE | TKUI_STYLE_PADDING | TKUI_STYLE_RADIUS;
    style.font_size = 18;
    style.padding = 12;
    style.radius = 8;
    demo_remember_status(view, tkui_set_style_utf8(view->breadcrumb_disabled, &style));
    demo_remember_status(view,
                         tkui_breadcrumb_bar_set_items_utf8(
                             view->breadcrumb_disabled, demo_breadcrumb_items, count));
    tkui_set_enabled(view->breadcrumb_disabled, 0);

    row = demo_layout(view, tkui_row_layout(page), TKUI_FILL, 34, 0, 16);
    view->breadcrumb_reset =
        demo_layout(view, tkui_button_utf8(row, "Reset breadcrumb path"), 190, 34, 0, 0);
    demo_remember_status(view,
                         tkui_button_set_variant(view->breadcrumb_reset, TKUI_BUTTON_SECONDARY));
    view->breadcrumb_enabled = demo_layout(
        view, tkui_checkbox_utf8(row, "Breadcrumb navigation enabled"), TKUI_FILL, 34, 0, 0);
    tkui_set_checked(view->breadcrumb_enabled, 1);
    view->breadcrumb_status =
        demo_appearance_add(view, demo_label_utf8(view, page, "", TKUI_FILL, 46), DEMO_MUTED);
    demo_breadcrumb_page_refresh(view, count);
    demo_appearance_add(
        view,
        demo_label_utf8(
            view,
            page,
            "Tab enters the bar. Left / Right and Home / End move between visible items.\n"
            "Enter / Space activates an item; Down opens the ellipsis menu. "
            "Escape closes the menu.\n"
            "Choosing a location updates both paths. Reset restores the complete hierarchy.",
            TKUI_FILL,
            66),
        DEMO_MUTED);

    demo_remember_status(
        view, tkui_on_event_utf8(view->breadcrumb_path, demo_breadcrumb_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->breadcrumb_compact, demo_breadcrumb_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->breadcrumb_reset, demo_breadcrumb_page_event, view, NULL));
    demo_remember_status(
        view, tkui_on_event_utf8(view->breadcrumb_enabled, demo_breadcrumb_page_event, view, NULL));
}

#endif
