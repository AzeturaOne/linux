#ifndef WAYLAND_H
#define WAYLAND_H

#include <wayland-client.h>
#include "buffer.h"

typedef enum {
    UNCONFIGURED = 0,
    CONFIGURED = 1,
    SHOULD_CLOSE = 2
} wayland_status_e;

typedef struct {
    buffer_s *buffer;
    struct wl_buffer *wayland_buffer;
} wayland_buffer_s;

typedef struct {
    /* Wayland compositor objects */
    struct wl_display *display;
    struct wl_registry *registry;
    struct wl_compositor *compositor;
    struct wl_shm *shm;
    struct xdg_wm_base *wm_base;

    /* Wayland window objects */
    struct wl_surface *surface;
    struct xdg_surface *xdg_surface;
    struct xdg_toplevel *toplevel;

    /* Synchronizing with the monitor's frame rate */
    struct wl_callback *frame_callback;
    int frame_pending;

    /* Window objects */
    int id;
    char* name;
    wayland_status_e status;
    int width, height;

} window_s;

int create_window(window_s *window, const char *name);
int destroy_window(window_s *window);
int create_wayland_buffer(window_s *window, wayland_buffer_s *buffer);
int render_frame(window_s *window, wayland_buffer_s *buffer);
int destroy_wayland_buffer(wayland_buffer_s *buffer);
int wait_for_free_buffer(window_s *window, buffer_s buffers[2]);
#endif //WAYLAND_H
