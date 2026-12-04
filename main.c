#include <stdlib.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "wolfram_frontend.h"

#define GRID_WIDTH  400
#define GRID_ROWS   300
#define WINDOW_W    1200
#define WINDOW_H    900

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return EXIT_FAILURE;
    }

    wf_view_t view;
    if (!wf_view_create(&view, "Wolfram CA", WINDOW_W, WINDOW_H, GRID_WIDTH, GRID_ROWS)) {
        SDL_Log("wf_view_create failed: %s", SDL_GetError());
        wf_view_destroy(&view);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            running = running && wf_view_handle_event(&view, &e);

        wf_view_update(&view, SDL_GetTicksNS());
        wf_view_render(&view);
    }

    wf_view_destroy(&view);
    SDL_Quit();
    return EXIT_SUCCESS;
}
