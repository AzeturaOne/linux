CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
CPPFLAGS = -Isource
LDFLAGS ?=
LDLIBS   = -lwayland-client -lrt

WAYLAND_SCANNER   ?= wayland-scanner
WAYLAND_PROTOCOLS := $(shell pkg-config --variable=pkgdatadir wayland-protocols 2>/dev/null || echo /usr/share/wayland-protocols)
XDG_SHELL_XML     := $(WAYLAND_PROTOCOLS)/stable/xdg-shell/xdg-shell.xml

SRC_DIR  = source
TARGET   = window-pipe

XDG_H    = $(SRC_DIR)/xdg-shell.h
XDG_C    = $(SRC_DIR)/xdg-shell.c

SRCS     = $(SRC_DIR)/main.c \
           $(SRC_DIR)/buffer.c \
           $(SRC_DIR)/pipe.c \
           $(SRC_DIR)/wayland.c \
           $(XDG_C)

OBJS     = $(SRCS:.c=.o)

.PHONY: all clean static

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $(OBJS) $(LDLIBS)

$(SRC_DIR)/wayland.o: $(SRC_DIR)/wayland.c $(XDG_H)

$(SRC_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(XDG_H): $(XDG_SHELL_XML)
	$(WAYLAND_SCANNER) client-header $< $@

$(XDG_C): $(XDG_SHELL_XML)
	$(WAYLAND_SCANNER) private-code $< $@

static:
	$(MAKE) CC=musl-gcc LDFLAGS="-static"

clean:
	rm -f $(OBJS) $(TARGET) $(XDG_H) $(XDG_C)