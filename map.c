#include "map.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Band boundaries in z units. Blurred Rule 30 is skewed slightly low, so this
 * measures out to roughly 21% water, 59% grass, 17% rock and 3% snow peaks. */
#define WATER_LEVEL  (-0.6f)
#define GRASS_LEVEL  (0.7f)
#define ROCK_LEVEL   (1.3f)

/* xorshift32, same generator the backend uses for random rows. */
static uint32_t next_u32(uint32_t *s)
{
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

/* Standard normal sample via Box-Muller. */
static float gaussian(uint32_t *s)
{
    float u1 = ((float)(next_u32(s) >> 8) + 1.0f) / 16777217.0f; /* (0, 1] */
    float u2 = (float)(next_u32(s) >> 8) / 16777216.0f;
    return sqrtf(-2.0f * logf(u1)) * cosf(6.28318531f * u2);
}

static size_t ring_slot(size_t head, size_t back, size_t n)
{
    return (head + n - back % n) % n;
}

/* Blur the current CA row horizontally into the next hblur slot. */
static void push_hblur_row(map_t *m)
{
    size_t k = 2 * (size_t)m->radius + 1;
    m->hblur_head = (m->hblur_head + 1) % k;
    float *dst = m->hblur + m->hblur_head * m->width;
    ptrdiff_t w = (ptrdiff_t)m->width;

    for (ptrdiff_t x = 0; x < w; x++) {
        float sum = 0.0f;
        for (int i = -m->radius; i <= m->radius; i++) {
            ptrdiff_t xi = x + i;   /* radius < width, so one wrap at most */
            if (xi < 0)
                xi += w;
            else if (xi >= w)
                xi -= w;
            sum += m->kernel[i + m->radius] * (float)m->ca[xi];
        }
        dst[x] = sum;
    }
}

/* Blur the hblur ring vertically into a new raw terrain row. */
static float *push_height_row(map_t *m)
{
    size_t k = 2 * (size_t)m->radius + 1;
    m->height_head = (m->height_head + 1) % m->rows;
    float *dst = m->height + m->height_head * m->width;

    for (size_t x = 0; x < m->width; x++) {
        float sum = 0.0f;
        for (size_t i = 0; i < k; i++) {
            const float *src = m->hblur + ring_slot(m->hblur_head, i, k) * m->width;
            sum += m->kernel[i] * src[x];
        }
        dst[x] = sum;
    }
    return dst;
}

static void step_ca(map_t *m)
{
    rule30(m->ca, m->ca_next, m->width, WOLFRAM_EDGE_WRAP);
    uint8_t *t = m->ca;
    m->ca = m->ca_next;
    m->ca_next = t;
}

static void normalize_row(map_t *m, float *row)
{
    for (size_t x = 0; x < m->width; x++)
        row[x] = (row[x] - m->mean) / m->stddev + m->noise * gaussian(&m->rng);
}

static const float *height_row(const map_t *m, size_t row)
{
    return m->height + ring_slot(m->height_head, row, m->rows) * m->width;
}

/* Color terrain row `y` (0 = newest), lit from the north-west: the slope
 * across and down the map darkens or brightens it. The first and last rows
 * use themselves in place of the missing neighbour. */
static void shade_row(map_t *m, size_t y)
{
    size_t above = y > 0 ? y - 1 : y;
    size_t below = y + 1 < m->rows ? y + 1 : y;
    const float *h = height_row(m, y);
    const float *ha = height_row(m, above);
    const float *hb = height_row(m, below);
    uint32_t *dst = m->color + ring_slot(m->height_head, y, m->rows) * m->width;
    size_t last = m->width - 1;

    for (size_t x = 0; x < m->width; x++) {
        size_t left = x > 0 ? x - 1 : last;
        size_t right = x < last ? x + 1 : 0;
        float dx = h[left] - h[right];
        float dy = ha[x] - hb[x];
        float shade = 1.0f - 1.5f * (dx + dy);
        shade = shade < 0.6f ? 0.6f : shade > 1.3f ? 1.3f : shade;
        dst[x] = map_color(h[x], shade);
    }
}

bool map_init(map_t *m, size_t width, size_t rows, float sigma, float noise,
              uint32_t seed)
{
    memset(m, 0, sizeof *m);
    if (width < 3 || rows < 2 || sigma <= 0.0f)
        return false;

    m->width = width;
    m->rows = rows;
    m->noise = noise;
    m->rng = seed ? seed : 0x9E3779B9u;
    m->radius = (int)ceilf(3.0f * sigma);
    if ((size_t)m->radius >= width)
        return false;

    size_t k = 2 * (size_t)m->radius + 1;
    m->kernel = malloc(k * sizeof *m->kernel);
    m->ca = malloc(width);
    m->ca_next = malloc(width);
    m->hblur = malloc(k * width * sizeof *m->hblur);
    m->height = malloc(rows * width * sizeof *m->height);
    m->color = malloc(rows * width * sizeof *m->color);
    if (!m->kernel || !m->ca || !m->ca_next || !m->hblur || !m->height ||
        !m->color)
        return false;

    float total = 0.0f;
    for (int i = -m->radius; i <= m->radius; i++) {
        float w = expf(-(float)(i * i) / (2.0f * sigma * sigma));
        m->kernel[i + m->radius] = w;
        total += w;
    }
    for (size_t i = 0; i < k; i++)
        m->kernel[i] /= total;

    /* Random start so the chaos fills the whole row immediately; then run
     * past the transient before using any rows. */
    wolfram_init_row(m->ca, width, WOLFRAM_INIT_RANDOM, m->rng);
    for (size_t i = 0; i < width; i++)
        step_ca(m);
    for (size_t i = 0; i < k; i++) {
        step_ca(m);
        push_hblur_row(m);
    }

    /* Fill every terrain row raw, measure the stats, then normalize. */
    for (size_t r = 0; r < rows; r++) {
        step_ca(m);
        push_hblur_row(m);
        push_height_row(m);
    }

    double sum = 0.0, sum_sq = 0.0;
    size_t n = rows * width;
    for (size_t i = 0; i < n; i++) {
        sum += m->height[i];
        sum_sq += (double)m->height[i] * m->height[i];
    }
    m->mean = (float)(sum / (double)n);
    double var = sum_sq / (double)n - (double)m->mean * m->mean;
    m->stddev = var > 1e-12 ? (float)sqrt(var) : 1.0f;

    for (size_t r = 0; r < rows; r++)
        normalize_row(m, m->height + r * width);
    for (size_t r = 0; r < rows; r++)
        shade_row(m, r);
    return true;
}

void map_free(map_t *m)
{
    free(m->kernel);
    free(m->ca);
    free(m->ca_next);
    free(m->hblur);
    free(m->height);
    free(m->color);
    memset(m, 0, sizeof *m);
}

void map_advance(map_t *m)
{
    step_ca(m);
    push_hblur_row(m);
    normalize_row(m, push_height_row(m));

    /* Shading depends on the rows above and below, so besides the new row,
     * redo the one under it (it now has a row above) and the bottom one (the
     * row below it was just dropped). */
    shade_row(m, 0);
    shade_row(m, 1);
    shade_row(m, m->rows - 1);
}

float map_height_at(const map_t *m, size_t row, ptrdiff_t x)
{
    ptrdiff_t w = (ptrdiff_t)m->width;
    x = (x % w + w) % w;
    return m->height[ring_slot(m->height_head, row, m->rows) * m->width + (size_t)x];
}

static float clamp01(float t)
{
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}

static uint32_t mix_rgb(const uint8_t a[3], const uint8_t b[3], float t, float shade)
{
    uint32_t c = 0xFF000000u;
    for (int i = 0; i < 3; i++) {
        float v = ((float)a[i] + ((float)b[i] - (float)a[i]) * t) * shade;
        uint32_t u = (uint32_t)(v < 0.0f ? 0.0f : v > 255.0f ? 255.0f : v);
        c |= u << (16 - 8 * i);
    }
    return c;
}

uint32_t map_color(float z, float shade)
{
    static const uint8_t deep[3]  = {  12,  40, 110 };
    static const uint8_t shore[3] = {  50, 120, 200 };
    static const uint8_t low[3]   = {  70, 150,  60 };
    static const uint8_t high[3]  = {  30,  95,  35 };
    static const uint8_t rock1[3] = { 105, 100,  95 };
    static const uint8_t rock2[3] = { 150, 148, 145 };
    static const uint8_t snow1[3] = { 225, 230, 235 };
    static const uint8_t snow2[3] = { 255, 255, 255 };

    if (z < WATER_LEVEL) /* water stays flat; no relief shading */
        return mix_rgb(deep, shore, clamp01((z + 2.0f) / (WATER_LEVEL + 2.0f)), 1.0f);
    if (z < GRASS_LEVEL)
        return mix_rgb(low, high, (z - WATER_LEVEL) / (GRASS_LEVEL - WATER_LEVEL), shade);
    if (z < ROCK_LEVEL)
        return mix_rgb(rock1, rock2, (z - GRASS_LEVEL) / (ROCK_LEVEL - GRASS_LEVEL), shade);
    return mix_rgb(snow1, snow2, clamp01((z - ROCK_LEVEL) / 1.0f), shade);
}

void map_fill_pixels(const map_t *m, void *pixels, int pitch)
{
    for (size_t y = 0; y < m->rows; y++) {
        uint8_t *dst = (uint8_t *)pixels + y * (size_t)pitch;
        const uint32_t *src = m->color + ring_slot(m->height_head, y, m->rows) * m->width;
        memcpy(dst, src, m->width * sizeof *src);
    }
}

/* ---- ./map viewer ------------------------------------------------------ */

/* Build with -DMAP_NO_VIEWER to link the terrain into another program. */
#ifndef MAP_NO_VIEWER

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#define MAP_WIDTH      300
#define MAP_ROWS       200      /* visible rows */
#define MAP_SIGMA      4.0f
#define MAP_NOISE      0.08f
#define WINDOW_W       1200
#define WINDOW_H       800
#define MIN_ROWS_PER_SEC 1.0
#define MAX_ROWS_PER_SEC 240.0

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;      /* MAP_WIDTH x (MAP_ROWS + 1) */
    map_t map;
    bool paused;
    bool show_overlay;
    double rows_per_sec;
    double progress;           /* fraction of the next row scrolled in */
    uint32_t seed;
} map_app_t;

/* Fill the texture: texel row 0 is the newest terrain row, which is only
 * partly on screen while it scrolls in. */
static bool upload_map(map_app_t *a)
{
    void *pixels;
    int pitch;
    if (!SDL_LockTexture(a->texture, NULL, &pixels, &pitch))
        return false;
    map_fill_pixels(&a->map, pixels, pitch);
    SDL_UnlockTexture(a->texture);
    return true;
}

static void draw_legend(const map_app_t *a, float x, float y)
{
    static const struct { float z; const char *name; } bands[] = {
        { 2.0f, "snow" }, { 1.0f, "rock" }, { 0.25f, "grass" }, { -1.0f, "water" },
    };
    const float ch = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;

    for (size_t i = 0; i < SDL_arraysize(bands); i++) {
        uint32_t c = map_color(bands[i].z, 1.0f);
        SDL_SetRenderDrawColor(a->renderer, (c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 255);
        SDL_FRect sw = { x, y, ch, ch };
        SDL_RenderFillRect(a->renderer, &sw);
        SDL_SetRenderDrawColor(a->renderer, 255, 255, 255, 255);
        SDL_RenderDebugText(a->renderer, x + ch + 6.0f, y, bands[i].name);
        x += ch + 6.0f + ch * (float)SDL_strlen(bands[i].name) + 16.0f;
    }
}

static void render_map(map_app_t *a)
{
    SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 255);
    SDL_RenderClear(a->renderer);

    int out_w = 0, out_h = 0;
    SDL_GetCurrentRenderOutputSize(a->renderer, &out_w, &out_h);
    size_t visible = a->map.rows - 1;
    float cell = SDL_min((float)out_w / (float)a->map.width,
                         (float)out_h / (float)visible);
    SDL_Rect view;
    view.w = (int)(cell * (float)a->map.width);
    view.h = (int)(cell * (float)visible);
    view.x = (out_w - view.w) / 2;
    view.y = (out_h - view.h) / 2;

    if (upload_map(a)) {
        /* Shift down by the scroll progress so the newest row slides in. */
        SDL_FRect dst = { (float)view.x,
                          (float)view.y - cell * (1.0f - (float)a->progress),
                          (float)view.w, cell * (float)a->map.rows };
        SDL_SetRenderClipRect(a->renderer, &view);
        SDL_RenderTexture(a->renderer, a->texture, NULL, &dst);
        SDL_SetRenderClipRect(a->renderer, NULL);
    }

    if (a->show_overlay) {
        const float line = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE + 6.0f;
        const float pad = 8.0f;
        SDL_FRect bg = { (float)view.x, (float)view.y, (float)view.w, pad * 2.0f + line * 3.0f };
        SDL_SetRenderDrawColor(a->renderer, 0, 0, 0, 160);
        SDL_RenderFillRect(a->renderer, &bg);

        float x = (float)view.x + pad, y = (float)view.y + pad;
        SDL_SetRenderDrawColor(a->renderer, 255, 255, 255, 255);
        SDL_RenderDebugTextFormat(a->renderer, x, y,
                                  "Rule 30 terrain  %zux%zu  blur sigma %.1f  noise %.2f  %.0f rows/s  seed %08x%s",
                                  a->map.width, visible, (double)MAP_SIGMA, (double)a->map.noise,
                                  a->rows_per_sec, (unsigned)a->seed,
                                  a->paused ? "  [paused]" : "");
        y += line;
        draw_legend(a, x, y);
        y += line;
        SDL_SetRenderDrawColor(a->renderer, 170, 170, 170, 255);
        SDL_RenderDebugText(a->renderer, x, y,
                            "space pause  up/down speed  r new map  h hide  esc quit");
    }

    SDL_RenderPresent(a->renderer);
}

static bool reset_map(map_app_t *a)
{
    map_free(&a->map);
    a->progress = 0.0;
    return map_init(&a->map, MAP_WIDTH, MAP_ROWS + 1, MAP_SIGMA, MAP_NOISE, a->seed);
}

/* Returns false when the app should quit. */
static bool handle_map_event(map_app_t *a, const SDL_Event *e)
{
    if (e->type == SDL_EVENT_QUIT)
        return false;
    if (e->type != SDL_EVENT_KEY_DOWN)
        return true;

    switch (e->key.key) {
    case SDLK_ESCAPE:
    case SDLK_Q:
        return false;
    case SDLK_SPACE:
        if (!e->key.repeat)
            a->paused = !a->paused;
        break;
    case SDLK_UP:
        a->rows_per_sec = SDL_min(a->rows_per_sec * 1.5, MAX_ROWS_PER_SEC);
        break;
    case SDLK_DOWN:
        a->rows_per_sec = SDL_max(a->rows_per_sec / 1.5, MIN_ROWS_PER_SEC);
        break;
    case SDLK_R:
        a->seed = (uint32_t)SDL_GetTicksNS() | 1u;
        if (!reset_map(a)) {
            SDL_Log("map_init failed");
            return false;
        }
        break;
    case SDLK_H:
        a->show_overlay = !a->show_overlay;
        break;
    default:
        break;
    }
    return true;
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return EXIT_FAILURE;
    }

    map_app_t a = { 0 };
    a.show_overlay = true;
    a.rows_per_sec = 20.0;
    a.seed = (uint32_t)SDL_GetTicksNS() | 1u;

    int status = EXIT_FAILURE;
    if (!reset_map(&a)) {
        SDL_Log("map_init failed");
        goto done;
    }
    if (!SDL_CreateWindowAndRenderer("Rule 30 terrain", WINDOW_W, WINDOW_H,
                                     SDL_WINDOW_RESIZABLE, &a.window, &a.renderer)) {
        SDL_Log("SDL_CreateWindowAndRenderer failed: %s", SDL_GetError());
        goto done;
    }
    SDL_SetRenderVSync(a.renderer, 1);
    SDL_SetRenderDrawBlendMode(a.renderer, SDL_BLENDMODE_BLEND);

    a.texture = SDL_CreateTexture(a.renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING,
                                  MAP_WIDTH, MAP_ROWS + 1);
    if (!a.texture) {
        SDL_Log("SDL_CreateTexture failed: %s", SDL_GetError());
        goto done;
    }
    SDL_SetTextureScaleMode(a.texture, SDL_SCALEMODE_NEAREST);

    Uint64 last = SDL_GetTicksNS();
    bool running = true;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            running = running && handle_map_event(&a, &e);

        Uint64 now = SDL_GetTicksNS();
        double dt = (double)(now - last) / (double)SDL_NS_PER_SECOND;
        last = now;
        if (!a.paused) {
            /* Cap catch-up so a stall doesn't regenerate the whole screen. */
            a.progress += SDL_min(dt * a.rows_per_sec, (double)MAP_ROWS);
            while (a.progress >= 1.0) {
                map_advance(&a.map);
                a.progress -= 1.0;
            }
        }

        render_map(&a);
    }
    status = EXIT_SUCCESS;

done:
    map_free(&a.map);
    if (a.texture)
        SDL_DestroyTexture(a.texture);
    if (a.renderer)
        SDL_DestroyRenderer(a.renderer);
    if (a.window)
        SDL_DestroyWindow(a.window);
    SDL_Quit();
    return status;
}

#endif /* MAP_NO_VIEWER */
