#ifndef PIPE_H
#define PIPE_H

#include <sys/types.h>
#include "buffer.h"

typedef struct {
    int file_descriptor;
    char *path;
} pipe_s;

int pipe_create(pipe_s *pipe);
int pipe_connect(pipe_s *pipe, int mode);
int pipe_remove(pipe_s *pipe);
ssize_t pipe_read_memory(int file_descriptor, buffer_s *buffer);
ssize_t pipe_write_memory(int file_descriptor, const buffer_s *buffer);
ssize_t pipe_read_text(int file_descriptor, char *text);
ssize_t pipe_write_text(int file_descriptor, const char *text);

#endif //PIPE_H