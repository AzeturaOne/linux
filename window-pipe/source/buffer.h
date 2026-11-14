#ifndef BUFFER_H
#define BUFFER_H

#define _POSIX_C_SOURCE 200809L

#include <sys/mman.h>

typedef enum {
    COMPOSITOR,
    CLIENT,
    FREE
} buffer_ownership_e;

typedef struct {
    int file_descriptor;
    buffer_ownership_e ownership;
    void *memory;
    size_t size;
} buffer_s;

int buffer_create(buffer_s *buffer);
int buffer_remove(buffer_s *buffer);

#endif //BUFFER_H