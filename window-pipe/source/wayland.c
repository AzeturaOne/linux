#include "xdg-shell.h"
#include "wayland.h"

#include <stdio.h>
#include <string.h>
#include <wayland-client.h>
#include <stdlib.h>

/* Events for output synchronization */
static void frame_done(void *data, struct wl_callback *callback, uint32_t time) {
    window_s *window = data;
    wl_callback_destroy(callback);
    window->frame_callback = NULL;
    window->frame_pending = 0;
}

static const struct wl_callback_listener frame_listener = {
    .done = frame_done,
};

/* Events for window buffers */
static void buffer_release(void *data, struct wl_buffer *wl_buffer) {

    buffer_s *buffer = (buffer_s *) data;
    buffer->ownership = FREE;
}

static const struct wl_buffer_listener buffer_listener = {
    .release = buffer_release,
};

/* Events for window content */
static void surface_configure(void *data, struct xdg_surface *xdg_surface, uint32_t serial) {
    window_s *window = data;

    xdg_surface_ack_configure(xdg_surface, serial);
    if (window->status == UNCONFIGURED) {
        window->status = CONFIGURED;
    }

    wl_surface_commit(window->surface);
}

static const struct xdg_surface_listener surface_listener = {
    .configure = surface_configure,
};

/* Events for window */
static void toplevel_configure(void *data, struct xdg_toplevel *toplevel,
                               int32_t width, int32_t height, struct wl_array *states) {
    window_s *window = data;
    if (width > 0 && height > 0) {
        window->width = width;
        window->height = height;
    }
    else {
        window->width = 800;
        window->height = 600;
    }
}

static void toplevel_close(void *data, struct xdg_toplevel *toplevel) {
    window_s *window = data;
    window->status = SHOULD_CLOSE;
}

static const struct xdg_toplevel_listener toplevel_listener = {
    .configure = toplevel_configure,
    .close = toplevel_close,
};

/* Events for all windows */
static void wm_base_ping(void *data, struct xdg_wm_base *wm_base, uint32_t serial) {
    xdg_wm_base_pong(wm_base, serial);
}

static const struct xdg_wm_base_listener wm_base_listener = {
    .ping = wm_base_ping,
};

/* Events for exploring a composer's capabilities */
static void registry_global(void *data, struct wl_registry *registry,
                            uint32_t name, const char *interface, uint32_t version) {
    window_s *window = data;

    if (strcmp(interface, wl_compositor_interface.name) == 0)
        window->compositor = wl_registry_bind(registry, name, &wl_compositor_interface, 4);
    else if (strcmp(interface, xdg_wm_base_interface.name) == 0)
        window->wm_base = wl_registry_bind(registry, name, &xdg_wm_base_interface, 1);
    else if (strcmp(interface, wl_shm_interface.name) == 0)
        window->shm = wl_registry_bind(registry, name, &wl_shm_interface, 1);
}

static void registry_global_remove(void *data, struct wl_registry *wl_registry, uint32_t name) {

}

static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

/* Main functions */
int create_window(window_s* window, const char *name) {
    /* Connect to compositor */
    window->display = wl_display_connect(NULL);
    if (!window->display) {
        fprintf(stderr, "Failed to connect to display.\n");
        return 1;
    }

    /* Checking and connect to required protocol extensions */
    window->registry = wl_display_get_registry(window->display);
    wl_registry_add_listener(window->registry, &registry_listener, window);
    wl_display_roundtrip(window->display);
    if (!window->compositor || !window->wm_base) {
        fprintf(stderr, "Composer does not support the capabilities required by the application.\n");
        return 1;
    }

    /* Turn on ping/pong */
    xdg_wm_base_add_listener(window->wm_base, &wm_base_listener, NULL);

    window->surface = wl_compositor_create_surface(window->compositor);

    window->xdg_surface = xdg_wm_base_get_xdg_surface(window->wm_base, window->surface);
    xdg_surface_add_listener(window->xdg_surface, &surface_listener, window);

    /* Setting role basis window */
    window->toplevel = xdg_surface_get_toplevel(window->xdg_surface);
    xdg_toplevel_add_listener(window->toplevel, &toplevel_listener, window);

    xdg_toplevel_set_title(window->toplevel, name);
    wl_surface_commit(window->surface);
    wl_display_roundtrip(window->display);
    return 0;
}

int destroy_window(window_s *window) {

    xdg_toplevel_destroy(window->toplevel);
    xdg_surface_destroy(window->xdg_surface);
    wl_surface_destroy(window->surface);
    xdg_wm_base_destroy(window->wm_base);
    wl_compositor_destroy(window->compositor);
    wl_registry_destroy(window->registry);
    wl_display_disconnect(window->display);
    return 0;
}

int create_wayland_buffer(window_s *window, wayland_buffer_s *buffer) {
    struct wl_shm_pool *pool = wl_shm_create_pool(window->shm, buffer->buffer->file_descriptor, buffer->buffer->size);
    if (!pool) return -1;

     buffer->wayland_buffer = wl_shm_pool_create_buffer(
        pool, 0, window->width, window->height, window->width * 4, WL_SHM_FORMAT_XRGB8888
    );
    wl_shm_pool_destroy(pool);

    if (!buffer->wayland_buffer) return -1;

    wl_buffer_add_listener(buffer->wayland_buffer, &buffer_listener, buffer->buffer);
    buffer->buffer->ownership = FREE;

    return 0;
}

int render_frame(window_s *window, wayland_buffer_s *buffer) {
    if (window->status != CONFIGURED) {
        return -1;
    }

    if (buffer->buffer->ownership != FREE) {
        fprintf(stderr, "Buffer busy, skipping frame!\n");
        return -1;
    }

    buffer->buffer->ownership = COMPOSITOR;

    wl_surface_attach(window->surface, buffer->wayland_buffer, 0, 0);
    wl_surface_damage_buffer(window->surface, 0, 0, window->width, window->height);

    window->frame_pending = 1;
    window->frame_callback = wl_surface_frame(window->surface);
    wl_callback_add_listener(window->frame_callback, &frame_listener, window);

    wl_surface_commit(window->surface);

    return 0;
}

int destroy_wayland_buffer(wayland_buffer_s *buffer) {
    if (!buffer) return -1;

    if (buffer->wayland_buffer) {
        wl_buffer_destroy(buffer->wayland_buffer);
        buffer->wayland_buffer = NULL;
    }

    if (buffer->buffer) {
        buffer->buffer->ownership = FREE;
    }

    return 0;
}

int wait_for_free_buffer(window_s *window, buffer_s buffers[2]) {
    while (window->status != SHOULD_CLOSE) {
        if (buffers[0].ownership == FREE) return 0;
        if (buffers[1].ownership == FREE) return 1;

        if (wl_display_dispatch(window->display) < 0) {
            return -1;
        }
    }
    return -1;
}
