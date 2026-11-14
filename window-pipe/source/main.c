#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <wayland-client.h>
#include <poll.h>

#include "buffer.h"
#include "pipe.h"
#include "wayland.h"
int create_app(window_s *window, pipe_s *control_pipe, pipe_s *frame_pipe) {
    int status = 0;

    if (create_window(window, "Wayland Stream") != 0) status |= -1;

    if (pipe_create(control_pipe) < 0 || pipe_create(frame_pipe) < 0) status |= -1;
    return status;
}

int destroy_app(wayland_buffer_s wayland_buffers[2], buffer_s buffers[2], window_s *window,
                pipe_s *control_pipe, pipe_s *frame_pipe) {
    int status = 0;
    for (int i = 0; i < 2; i++) {
        status |= destroy_wayland_buffer(&wayland_buffers[i]);
        status |= buffer_remove(&buffers[i]);
    }
    status |= destroy_window(window);
    status |= pipe_remove(control_pipe);
    status |= pipe_remove(frame_pipe);
    return status;
}

int main(void) {
    struct pollfd fds[2];

    window_s window = {0};
    pipe_s control_pipe = { .path = "/tmp/wl_control", .file_descriptor = -1 };
    pipe_s frame_pipe   = { .path = "/tmp/wl_frames",  .file_descriptor = -1 };
    if (create_app(&window, &control_pipe, &frame_pipe) == -1) {
        return -1;
    }

    if (pipe_connect(&control_pipe, O_WRONLY) < 0) {
        return 1;
    }

    char resize_text[100];
    snprintf(resize_text, sizeof(resize_text), "resize %d %d", window.width, window.height);
    if (pipe_write_text(control_pipe.file_descriptor, resize_text) < 0) {
        fprintf(stderr, "Failed to write resize command.\n");
        return 1;
    }
    printf(": %dx%d\n", window.width, window.height);

    buffer_s raw_buffers[2] = {
        { .size = (size_t)(window.width * window.height * 4) },
        { .size = (size_t)(window.width * window.height * 4) }
    };
    wayland_buffer_s wl_buffers[2] = {
        { .buffer = &raw_buffers[0], .wayland_buffer = NULL },
        { .buffer = &raw_buffers[1], .wayland_buffer = NULL }
    };
    for (int i = 0; i < 2; i++) {
        if (buffer_create(&raw_buffers[i]) < 0) {
            fprintf(stderr, "Failed to create buffer.\n");
            return 1;
        }
        if (create_wayland_buffer(&window, &wl_buffers[i]) < 0) {
            fprintf(stderr, "Failed to register Wayland buffer.\n");
            return 1;
        }
    }

    /* stub */
    for (ssize_t i = 0; i < window.width * window.height; i++) {
        ((uint32_t*)raw_buffers[0].memory)[i] = 0xFFE7E2E0;
    };
    render_frame(&window, &wl_buffers[0]);
    wl_display_flush(window.display);

    if (pipe_connect(&frame_pipe, O_RDWR) < 0) {
        return 1;
    }

    int wl_display_fd = wl_display_get_fd(window.display);
    fds[0].fd = wl_display_fd;
    fds[0].events = POLLIN;
    fds[1].fd = frame_pipe.file_descriptor;
    fds[1].events = POLLIN;

    while (window.status != SHOULD_CLOSE) {
        while (wl_display_prepare_read(window.display) != 0) {
            wl_display_dispatch_pending(window.display);
        }
        wl_display_flush(window.display);

        if (poll(fds, 2, -1) < 0) {
            wl_display_cancel_read(window.display);
            break;
        }

        if (fds[0].revents & POLLIN) {
            wl_display_read_events(window.display);
            wl_display_dispatch_pending(window.display);
        } else {
            wl_display_cancel_read(window.display);
        }

        if (fds[1].revents & POLLIN) {
            int free_idx = wait_for_free_buffer(&window, raw_buffers);
            if (free_idx != -1) {
                ssize_t bytes = pipe_read_memory(frame_pipe.file_descriptor, &raw_buffers[free_idx]);
                if (bytes > 0) {
                    while (window.frame_pending && window.status != SHOULD_CLOSE) {
                        if (wl_display_dispatch(window.display) < 0) {
                            window.status = SHOULD_CLOSE;
                            break;
                        }
                    }

                    if (window.status != SHOULD_CLOSE) {
                        render_frame(&window, &wl_buffers[free_idx]);
                        wl_display_flush(window.display);
                    }
                }
            }
        }
    }
    return destroy_app(wl_buffers, raw_buffers, &window, &control_pipe, &frame_pipe);
}