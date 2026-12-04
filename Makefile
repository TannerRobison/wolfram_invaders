CC      ?= cc
CFLAGS  ?= -std=c11 -O2 -Wall -Wextra -Wpedantic
SDL_CFLAGS := $(shell pkg-config --cflags sdl3)
SDL_LIBS   := $(shell pkg-config --libs sdl3)
TTF_CFLAGS := $(shell pkg-config --cflags sdl3-ttf)
TTF_LIBS   := $(shell pkg-config --libs sdl3-ttf)

SRCS := main.c wolfram_frontend.c wolfram_backend.c
OBJS := $(SRCS:.c=.o)
MAP_OBJS := map.o wolfram_backend.o
GAME_OBJS := menu.o story.o finale.o ui_text.o render_game.o game.o map_core.o wolfram_backend.o

wolfram: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(SDL_LIBS)

map: $(MAP_OBJS)
	$(CC) $(CFLAGS) -o $@ $(MAP_OBJS) $(SDL_LIBS) -lm

wolfram_invaders: $(GAME_OBJS)
	$(CC) $(CFLAGS) -o $@ $(GAME_OBJS) $(TTF_LIBS) $(SDL_LIBS) -lm

# Fonts load from fonts/ next to the binary.
ui_text.o: ui_text.c ui_text.h
	$(CC) $(CFLAGS) $(SDL_CFLAGS) $(TTF_CFLAGS) -c $< -o $@

# map.c without its ./map viewer main(), for linking into ./wolfram_invaders.
map_core.o: map.c map.h wolfram_backend.h
	$(CC) $(CFLAGS) -DMAP_NO_VIEWER -c $< -o $@

all: wolfram map wolfram_invaders

%.o: %.c wolfram_backend.h wolfram_frontend.h map.h game.h render_game.h ui_text.h menu.h story.h finale.h
	$(CC) $(CFLAGS) $(SDL_CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(GAME_OBJS) map.o wolfram map wolfram_invaders game

.PHONY: all clean
