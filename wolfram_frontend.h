#ifndef WOLFRAM_FRONTEND_H
#define WOLFRAM_FRONTEND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#include "wolfram_backend.h"

/*
 * SDL3 front end for the elementary cellular automata in wolfram_backend.
 *
 * Any of the 256 elementary rules can be shown. The view owns a `width` x
 * `rows` grid (one byte per cell, row-major, row 0 at the top). It is seeded
 * with wolfram_init_row() and evolved with the backend's rule0()..rule255()
 * step functions, then optionally scrolled: each wf_view_advance() drops the
 * top row and computes a new bottom row. Cells are uploaded one texel each to
 * a streaming texture and scaled up with nearest-neighbour filtering,
 * letterboxed to keep cells square.
 */

/* Backend step function signature shared by rule0()..rule255(). */
typedef void (*wf_step_fn)(const uint8_t *cur, uint8_t *next, size_t width,
                           wolfram_edge_t edge);

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;      /* width x rows, one texel per cell */

    uint8_t *grid;             /* rows * width cells */
    size_t width;
    size_t rows;

    uint8_t rule;              /* Wolfram code, 0-255 */
    wolfram_init_t init;
    wolfram_edge_t edge;
    uint32_t seed;

    bool paused;               /* stop scrolling */
    bool show_overlay;         /* rule name / help text */
    double steps_per_sec;      /* scroll speed */
    Uint64 last_step_ns;

    bool prompt_open;          /* 'p' rule-number popup is showing */
    char prompt_text[16];      /* what the user has typed so far */
    char prompt_error[64];     /* shown in red after a rejected entry, "" if none */

    Uint32 alive_argb;
    Uint32 dead_argb;
} wf_view_t;

/* Backend step function for `rule` (rule0..rule255). */
wf_step_fn wf_step_for_rule(uint8_t rule);

/* Backend metadata if `rule` is one of the notable rules, else NULL. */
const wolfram_rule_info_t *wf_notable_info(uint8_t rule);

/* Create window, renderer and texture and generate the initial grid.
 * Returns false (with SDL_GetError() set) on failure; call wf_view_destroy()
 * either way. SDL_Init(SDL_INIT_VIDEO) must already have succeeded. */
bool wf_view_create(wf_view_t *v, const char *title, int win_w, int win_h,
                    size_t width, size_t rows);

void wf_view_destroy(wf_view_t *v);

/* Switch rule, reset the initial state to the rule's suggested one (single
 * cell for rules without metadata) and regenerate the grid. */
void wf_view_set_rule(wf_view_t *v, uint8_t rule);

/* Regenerate the grid with the current rule/init/edge/seed. */
void wf_view_regenerate(wf_view_t *v);

/* Scroll one generation: shift rows up and step a new bottom row. */
void wf_view_advance(wf_view_t *v);

/* Advance as many generations as the elapsed time and speed call for. */
void wf_view_update(wf_view_t *v, Uint64 now_ns);

/* Draw grid and overlay, then present. */
void wf_view_render(wf_view_t *v);

/* Handle one event. Returns false when the app should quit. */
bool wf_view_handle_event(wf_view_t *v, const SDL_Event *e);

#endif /* WOLFRAM_FRONTEND_H */
