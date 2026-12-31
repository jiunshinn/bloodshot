// Send one drag to the private Sway socket created by wlr.sh.
#include "pointer.h"
#include <linux/input-event-codes.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static struct zwlr_virtual_pointer_manager_v1 *manager;
static void bind_global(void *data, struct wl_registry *registry, uint32_t name,
                        const char *interface, uint32_t version) {
    (void)data;
    (void)version;
    if (!strcmp(interface, zwlr_virtual_pointer_manager_v1_interface.name))
        manager = wl_registry_bind(registry, name, &zwlr_virtual_pointer_manager_v1_interface, 1);
}
static void removed(void *data, struct wl_registry *registry, uint32_t name) {
    (void)data;
    (void)registry;
    (void)name;
}
static uint32_t milliseconds(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000 + t.tv_nsec / 1000000;
}
int main(int argc, char **argv) {
    const char *runtime = getenv("XDG_RUNTIME_DIR");
    const char *display = getenv("WAYLAND_DISPLAY");
    if ((argc != 2 && argc != 6) || !runtime || !display || strcmp(runtime,argv[1]) ||
        !strstr(runtime, "/bloodshot-wlr.") || strcmp(display, "wayland-1") ||
        getenv("WAYLAND_SOCKET")) return 2;
    const uint32_t x1 = argc == 6 ? atoi(argv[2]) : 100;
    const uint32_t y1 = argc == 6 ? atoi(argv[3]) : 200;
    const uint32_t x2 = argc == 6 ? atoi(argv[4]) : 620;
    const uint32_t y2 = argc == 6 ? atoi(argv[5]) : 570;
    struct wl_display *d = wl_display_connect(NULL);
    if (!d) return 1;
    struct wl_registry *registry = wl_display_get_registry(d);
    struct wl_registry_listener events = {bind_global, removed};
    wl_registry_add_listener(registry, &events, NULL);
    if (wl_display_roundtrip(d) < 0 || !manager) return 1;
    struct zwlr_virtual_pointer_v1 *pointer =
        zwlr_virtual_pointer_manager_v1_create_virtual_pointer(manager, NULL);
    if (!pointer || wl_display_roundtrip(d) < 0) return 1;
    usleep(150000);
    for (int i = 0; i < 4; i++) {
        if (i == 0 || i == 2)
            zwlr_virtual_pointer_v1_motion_absolute(pointer, milliseconds(),
                i == 0 ? x1 : x2, i == 0 ? y1 : y2, 1600, 1000);
        else
            zwlr_virtual_pointer_v1_button(pointer, milliseconds(), BTN_LEFT,
                i == 1 ? WL_POINTER_BUTTON_STATE_PRESSED : WL_POINTER_BUTTON_STATE_RELEASED);
        zwlr_virtual_pointer_v1_frame(pointer);
        if (wl_display_roundtrip(d) < 0) return 1;
        usleep(130000);
    }
    zwlr_virtual_pointer_v1_destroy(pointer);
    wl_display_disconnect(d);
    return 0;
}
