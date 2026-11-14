#include "buffer.h"

#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>

int buffer_create(buffer_s *buffer) {
    char name[32];
    int file_descriptor = -1;
    int counter = 0;
    pid_t pid = getpid();

    while (counter < 100) {
        snprintf(name, sizeof(name), "/wl-%d-%d", pid, counter++);
        file_descriptor = shm_open(name, O_RDWR | O_CREAT | O_EXCL, 0600);

        if (file_descriptor >= 0) {
            break;
        }
    }

    if (file_descriptor < 0) {
        fprintf(stderr, "Failed to create shared memory.\n");
        return -1;
    }
    shm_unlink(name);

    if (ftruncate(file_descriptor, buffer->size) < 0) {
        close(file_descriptor);
        return -1;
    }

    buffer->memory = mmap(NULL, buffer->size, PROT_READ | PROT_WRITE, MAP_SHARED, file_descriptor, 0);
    if (buffer->memory == MAP_FAILED) {
        close(file_descriptor);
        return -1;
    }

    buffer->file_descriptor = file_descriptor;
    buffer->ownership = FREE;
    return 0;
}

int buffer_remove(buffer_s *buffer) {
    if (buffer->memory && buffer->memory != MAP_FAILED) {
        munmap(buffer->memory, buffer->size);
    }
    if (buffer->file_descriptor >= 0) {
        close(buffer->file_descriptor);
    }
    buffer->memory = NULL;
    buffer->file_descriptor = -1;
    return 0;
}