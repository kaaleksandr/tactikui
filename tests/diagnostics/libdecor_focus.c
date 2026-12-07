/** @file @brief Checks the pointer/touch references of the GTK plugin before the late cursor event. */
#include <stdint.h>

/* Compile the actual fixed plugin handler without copying its logic into the fixture. */
#include TACTIK_LIBDECOR_GTK_SOURCE

/**
 * @brief Tests the clearing of two types of focus, grab and save links of another window.
 * @return Zero on success or one on failure; no real Wayland proxies are created.
 */
int main(void)
{
    struct libdecor_plugin_gtk plugin = { 0 };
    struct libdecor_frame_gtk frame = { 0 };
    struct seat pointer_seat = { 0 };
    struct seat touch_seat = { 0 };
    struct seat empty_seat = { 0 };
    uintptr_t tokens[3] = { 0 };
    struct wl_surface *other = (struct wl_surface *)(void *)&tokens[2];

    /* Tags are only compared for identity; misnaming is caught by ASan. */
    frame.headerbar.wl_surface = (struct wl_surface *)(void *)&tokens[0];
    frame.shadow.wl_surface = (struct wl_surface *)(void *)&tokens[1];
    pointer_seat.pointer_focus = frame.headerbar.wl_surface;
    pointer_seat.touch_focus = other;
    pointer_seat.grabbed = true;
    touch_seat.pointer_focus = other;
    touch_seat.touch_focus = frame.shadow.wl_surface;
    touch_seat.grabbed = true;
    wl_list_init(&plugin.seat_list);
    wl_list_insert(&plugin.seat_list, &pointer_seat.link);
    wl_list_insert(&plugin.seat_list, &touch_seat.link);
    wl_list_insert(&plugin.seat_list, &empty_seat.link);

    tactik_release_frame_focus(&plugin, &frame);
    if (pointer_seat.pointer_focus || pointer_seat.grabbed || pointer_seat.touch_focus != other ||
        touch_seat.pointer_focus != other || touch_seat.touch_focus || !touch_seat.grabbed ||
        empty_seat.pointer_focus || empty_seat.touch_focus || empty_seat.grabbed)
    {
        return 1;
    }

    /* Real late handlers must stop before reading the removed decoration. */
    if (update_local_cursor(&pointer_seat))
    {
        return 1;
    }
    pointer_motion(&pointer_seat, NULL, 0, 0, 0);
    touch_motion(&touch_seat, NULL, 0, 0, 0, 0);
    return 0;
}
