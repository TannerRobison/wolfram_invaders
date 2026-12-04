#ifndef MAP_H
#define MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wolfram_backend.h"

/*
 * Scrolling terrain built from Rule 30.
 *
 * Each map_advance() evolves the automaton one generation with rule30() and
 * turns it into one new row of terrain: the 0/1 cells are smoothed with a
 * separable Gaussian blur (horizontally per row, vertically across the last
 * 2*radius+1 rows), normalized to standard-deviation units and given a little
 * Gaussian noise for texture. Rows are kept in a ring; row 0 is the newest.
 * Each row is also colored and shaded once, when it arrives, so drawing a
 * frame is just a copy.
 */

typedef struct {
    size_t width;            /* cells per row (wraps horizontally) */
    size_t rows;             /* terrain rows kept; one more than are visible */

    int radius;              /* Gaussian kernel radius, ~3 sigma */
    float *kernel;           /* 2*radius+1 normalized weights */

    uint8_t *ca;             /* current Rule 30 generation */
    uint8_t *ca_next;        /* scratch for the next generation */

    float *hblur;            /* ring of 2*radius+1 horizontally blurred CA rows */
    size_t hblur_head;       /* slot of the newest hblur row */

    float *height;           /* ring of `rows` terrain rows, z-scores */
    size_t height_head;      /* slot of the newest terrain row */
    uint32_t *color;         /* shaded ARGB rows, same ring slots as height */

    float mean, stddev;      /* raw blurred-height stats, measured at init */
    float noise;             /* stddev of added Gaussian noise, z units */
    uint32_t rng;
} map_t;

/* Allocate and fill the map. `sigma` is the blur width in cells, `noise` the
 * Gaussian noise strength in standard deviations; 3*sigma must be less than
 * `width`. Returns false on bad arguments or allocation failure; call
 * map_free() either way. */
bool map_init(map_t *m, size_t width, size_t rows, float sigma, float noise,
              uint32_t seed);

void map_free(map_t *m);

/* Add one terrain row at the top, dropping the oldest. */
void map_advance(map_t *m);

/* Height in z units at `row` (0 = newest) and column `x`, x wrapping. */
float map_height_at(const map_t *m, size_t row, ptrdiff_t x);

/* ARGB color for a height, scaled by `shade` (1.0 = unlit). Bands from high
 * to low: snow (white), rock (grey), grass (green), water (blue). */
uint32_t map_color(float z, float shade);

/* Copy the shaded terrain into an ARGB8888 image of width x rows (row 0 =
 * newest terrain row): map_color(), lit from the north-west so slopes show
 * relief. */
void map_fill_pixels(const map_t *m, void *pixels, int pitch);

#endif /* MAP_H */
