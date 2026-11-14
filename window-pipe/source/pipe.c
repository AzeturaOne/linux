#include "pipe.h"

#include <errno.h>
#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdint.h>
#include <string.h>

int pipe_create(pipe_s *pipe) {
    if (pipe == NULL || pipe->path == NULL) {
        fprintf(stderr, "Invalid pipe structure or path.\n");
        return -1;
    }

    unlink(pipe->path);

    if (mkfifo(pipe->path, 0666) < 0) {
        fprintf(stderr, "Failed to create pipe file.\n");
        return -1;
    }

    pipe->file_descriptor = -1;
    return 0;
}

int pipe_connect(pipe_s *pipe, int mode) {
    if (pipe == NULL || pipe->path == NULL) {
        fprintf(stderr, "Failed to open pipe because the structure is invalid.\n");
        return -1;
    }

    int file_descriptor = open(pipe->path, mode);
    if (file_descriptor < 0) {
        fprintf(stderr, "Failed to open pipe for reading.\n");
        return -1;
    }

    pipe->file_descriptor = file_descriptor;
    return 0;
}

int pipe_remove(pipe_s *pipe) {
    if (pipe == NULL) return -1;

    if (pipe->file_descriptor >= 0) {
        if (close(pipe->file_descriptor) < 0) {
            fprintf(stderr, "Failed to close pipe file descriptor.\n");
            return -1;
        }
        pipe->file_descriptor = -1;
    }

    if (pipe->path != NULL) {
        if (unlink(pipe->path) < 0) {
            fprintf(stderr, "Failed to unlink pipe file path.\n");
            return -1;
        }
        pipe->path = NULL;
    }

    return 0;
}

ssize_t pipe_read_memory(int file_descriptor, buffer_s *buffer) {
    if (file_descriptor < 0 || buffer == NULL || buffer->memory == NULL || buffer->size == 0) {
        fprintf(stderr, "Invalid pipe or buffer structure for reading memory.\n");
        return -1;
    }

    size_t total_bytes_read = 0;
    uint8_t *raw_memory = (uint8_t *)buffer->memory;

    while (total_bytes_read < buffer->size) {
        ssize_t bytes_read = read(file_descriptor,
                                  raw_memory + total_bytes_read,
                                  buffer->size - total_bytes_read);

        if (bytes_read < 0) {
            fprintf(stderr, "Failed to read data into buffer.\n");
            return -1;
        }

        if (bytes_read == 0) {
            fprintf(stderr, "FIFO writer closed before buffer was completely filled.\n");
            return 0; // Поток данных иссяк (писатель закрыл файл)
        }

        total_bytes_read += bytes_read;
    }

    return (ssize_t)total_bytes_read;
}

ssize_t pipe_write_memory(int file_descriptor, const buffer_s *buffer) {
    if (file_descriptor < 0 || buffer == NULL || buffer->memory == NULL || buffer->size == 0) {
        fprintf(stderr, "Invalid pipe or buffer structure for writing memory.\n");
        return -1;
    }

    size_t total_bytes_written = 0;
    const uint8_t *raw_memory = (const uint8_t *)buffer->memory;

    while (total_bytes_written < buffer->size) {
        ssize_t bytes_written = write(file_descriptor,
                                      raw_memory + total_bytes_written,
                                      buffer->size - total_bytes_written);

        if (bytes_written < 0) {
            if (errno == EINTR) continue;
            fprintf(stderr, "Failed to write data from buffer.\n");
            return -1;
        }

        total_bytes_written += bytes_written;
    }

    return (ssize_t)total_bytes_written;
}

ssize_t pipe_read_text(int file_descriptor, char *text) {
    if (file_descriptor < 0 || text == NULL) {
        fprintf(stderr, "Invalid pipe structure or buffer structure for reading text.\n");
        return -1;
    }

    size_t i = 0;
    char character;
    while (1) {
        ssize_t bytes_read = read(file_descriptor, &character, 1);
        if (bytes_read <= 0) return -1;
        text[i++] = character;
        if (character == '\0') break;
    }
    return i;
}

ssize_t pipe_write_text(int file_descriptor, const char *text) {
    if (file_descriptor < 0 || text == NULL || text[0] == '\0') {
        fprintf(stderr, "Invalid pipe structure or buffer structure for writing text.\n");
        return -1;
    }

    buffer_s text_buffer = {
        .memory = (void *)text,
        .size = strlen(text) + 1
    };
    return pipe_write_memory(file_descriptor, &text_buffer);
}