CC := gcc

SDL_CFLAGS := $(shell pkg-config --cflags sdl2 SDL2_image SDL2_mixer SDL2_ttf)
SDL_LIBS := $(shell pkg-config --libs sdl2 SDL2_image SDL2_mixer SDL2_ttf)

CPPFLAGS += $(SDL_CFLAGS)
CFLAGS += -std=c11 -Wall -Wextra -O2 -D_DEFAULT_SOURCE
LDLIBS += $(SDL_LIBS) -lm

TARGET := audiowave
SRCS := audiowave.c portada.c
OBJS := $(SRCS:.c=.o)

.PHONY: all run clean

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c portada.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

run: $(TARGET)
	./$(TARGET)

clean:
	$(RM) $(OBJS) $(TARGET)
