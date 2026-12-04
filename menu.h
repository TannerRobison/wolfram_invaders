#ifndef MENU_H
#define MENU_H

#include <stdbool.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#include "game.h"
#include "render_game.h"
#include "story.h"
#include "finale.h"

/*
 * Screens around the game: the opening dedication, main menu, controls,
 * pause menu and end-of-game results. White on black in IBM Plex Mono.
 * Owns the render_game_t and drives it while a game is being played.
 */

#define MENU_MAX_ITEMS 6

typedef enum {
    SCREEN_DEDICATION,
    SCREEN_MAIN,
    SCREEN_CONTROLS,
    SCREEN_PLAYING,
    SCREEN_PAUSED,         /* menu over the frozen game */
    SCREEN_FINALE,         /* closing scene after winning */
    SCREEN_RESULTS
} screen_t;

typedef struct {
    render_game_t rg;
    story_t story;
    finale_t finale;
    screen_t screen;
    float t;                        /* seconds on the current screen */
    int selected;                   /* highlighted menu item */
    game_difficulty_t difficulty;
    float over_t;                   /* seconds since the game ended */
    bool running;

    /* Item hit boxes from the last frame, for the mouse. */
    SDL_FRect item_rects[MENU_MAX_ITEMS];
    int item_count;
} menu_app_t;

/* Create the window, load fonts and start on the dedication. Returns false
 * with SDL_GetError() set; call menu_app_quit() either way. */
bool menu_app_init(menu_app_t *app, uint32_t seed);

void menu_app_quit(menu_app_t *app);

/* Route one event to the current screen. `in` collects gameplay presses. */
void menu_handle_event(menu_app_t *app, const SDL_Event *e, game_input_t *in);

/* Advance the current screen; runs the game while playing. */
void menu_update(menu_app_t *app, const game_input_t *in, float dt);

/* Draw the current screen and present. */
void menu_draw(menu_app_t *app);

void menu_set_screen(menu_app_t *app, screen_t s);

/* Filled heart centered at (cx, cy), `size` pixels from center to tip,
 * tilted by `angle` radians. */
void menu_draw_heart(SDL_Renderer *r, float cx, float cy, float size, float angle,
                     SDL_FColor color);

#endif /* MENU_H */
