#include "render_game.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ui_text.h"

#define MAP_SIGMA          4.0f
#define MAP_NOISE          0.08f
#define SCROLL_SPEED       12.0f    /* map rows per second */
#define FLIGHT_SPEED       60.0f    /* forward airspeed, only used to aim noses */
#define MAX_DT             0.05f

#define PLAYER_JET_SIZE    7.0f     /* half-length in world units */
#define ENEMY_JET_SIZE     7.0f
#define SUPPORT_SIZE       12.0f    /* C-130 half-length; ~1.7x the fighter */
#define SHADOW_X           3.0f     /* shadow offset at altitude 1, world units */
#define SHADOW_Y           5.0f

#define SUPPORT_APPROACH_TIME  0.6f
#define SUPPORT_DEPART_TIME    1.8f
#define SUPPORT_DOCK_X         24.0f  /* wingtip just clear of the player's */
#define SUPPORT_DOCK_Y         (-4.0f) /* slightly ahead, so its tail stays on screen */
#define SUPPORT_OFFSCREEN      30.0f  /* clears its half-span when starting/leaving */
#define SUPPORT_LOW_ALTITUDE   0.3f

#define CLOUD_SPEED        (SCROLL_SPEED * 1.6f) /* nearer the camera than the ground */
#define CLOUD_MARGIN       45.0f    /* spawn/despawn this far beyond the edges */
#define CLOUD_SPAWN_MIN    2.5f
#define CLOUD_SPAWN_MAX    5.5f
#define CLOUD_SHADOW       2.5f     /* shadow offset, multiples of SHADOW_X/Y */

#define HURT_FLASH_TIME    0.25f
#define PLANE_PIXELS       2        /* aircraft layer texels per map cell; 1 = as coarse as the map */
#define PICKUP_FX_TIME     1.1f     /* ring burst + floating label after collecting a power-up */
#define NUKE_SHAKE         9.0f     /* extra camera shake at detonation, pixels */
#define BOSS_SIZE          (BOSS_RADIUS * 1.3f) /* Black Halo half-span, world units */
#define BOSS_HALO_DASHES   16
#define BOSS_HIT_FLASH     0.08f
#define BOSS_MUZZLE_FLASH  0.15f
#define WRECK_TIME         3.5f     /* wreckage tumbling away after the kill */
#define BOOST_PEAK         14.0f    /* map speed multiplier at the height of a between-wave burst */
#define BOOST_SURGE        10.0f    /* world units the jet is drawn ahead at the peak */
#define BLUR_SHUTTER       (1.0f / 24.0f) /* seconds of motion smeared into each frame */
#define SHAKE_MAX          5.0f     /* camera shake at the peak of a burst, pixels */
#define TITLE_HOLD         1.2f     /* seconds the wave title stays up once the wave arrives */
#define STREAK_COUNT       48

static const float PI = 3.14159265f;

/* ---- jet geometry ------------------------------------------------------ */

typedef struct {
    vec2_t a, b, c;
    rg_part_t part;
} jet_tri_t;

/* Half-length 1, nose at y = -1, x to the right. */
static const jet_tri_t JET_TRIS[] = {
    { {  0.00f, -1.00f }, { -0.13f, -0.55f }, {  0.13f, -0.55f }, RG_PART_BODY },
    { { -0.13f, -0.55f }, {  0.13f, -0.55f }, {  0.13f,  0.85f }, RG_PART_BODY },
    { { -0.13f, -0.55f }, {  0.13f,  0.85f }, { -0.13f,  0.85f }, RG_PART_BODY },
    { { -0.12f, -0.25f }, { -0.90f,  0.40f }, { -0.12f,  0.45f }, RG_PART_WING },
    { {  0.12f, -0.25f }, {  0.12f,  0.45f }, {  0.90f,  0.40f }, RG_PART_WING },
    { { -0.12f,  0.55f }, { -0.42f,  0.95f }, { -0.12f,  0.90f }, RG_PART_WING },
    { {  0.12f,  0.55f }, {  0.12f,  0.90f }, {  0.42f,  0.95f }, RG_PART_WING },
    { {  0.00f, -0.72f }, { -0.07f, -0.42f }, {  0.07f, -0.42f }, RG_PART_COCKPIT },
    { { -0.07f, -0.42f }, {  0.00f, -0.28f }, {  0.07f, -0.42f }, RG_PART_COCKPIT },
    { { -0.08f,  0.85f }, {  0.08f,  0.85f }, {  0.00f,  1.15f }, RG_PART_FLAME },
};
#define JET_TRI_COUNT (sizeof JET_TRIS / sizeof JET_TRIS[0])

static const rg_jet_style_t PLAYER_STYLE = { {
    [RG_PART_BODY]    = { 0.62f, 0.68f, 0.76f, 1.0f },
    [RG_PART_WING]    = { 0.45f, 0.52f, 0.62f, 1.0f },
    [RG_PART_COCKPIT] = { 0.35f, 0.85f, 1.00f, 1.0f },
    [RG_PART_FLAME]   = { 1.00f, 0.65f, 0.15f, 0.9f },
} };

static const rg_jet_style_t ENEMY_STYLE = { {
    [RG_PART_BODY]    = { 0.62f, 0.20f, 0.18f, 1.0f },
    [RG_PART_WING]    = { 0.42f, 0.12f, 0.12f, 1.0f },
    [RG_PART_COCKPIT] = { 1.00f, 0.80f, 0.25f, 1.0f },
    [RG_PART_FLAME]   = { 1.00f, 0.45f, 0.10f, 0.9f },
} };

/* C-130K Hercules seen from above, half-length 1, nose at y = -1: straight
 * high wing spanning ~1.33x the length, four turboprop nacelles, rounded
 * nose, upswept tail cone and a tailplane. Propellers are drawn separately
 * so they can spin. */
#define QUAD(ax, ay, bx, by, cx, cy, dx, dy, part)                       \
    { { ax, ay }, { bx, by }, { cx, cy }, part },                        \
    { { ax, ay }, { cx, cy }, { dx, dy }, part }
#define NACELLE(x)                                                       \
    { { x, -0.50f }, { (x) - 0.045f, -0.43f }, { (x) + 0.045f, -0.43f }, RG_PART_ENGINE }, \
    QUAD((x) - 0.045f, -0.43f, (x) + 0.045f, -0.43f, (x) + 0.045f, 0.06f, (x) - 0.045f, 0.06f, RG_PART_ENGINE)

static const float CARGO_ENGINE_X[4] = { -0.85f, -0.42f, 0.42f, 0.85f };

static const jet_tri_t CARGO_TRIS[] = {
    /* nose and fuselage */
    { {  0.00f, -1.00f }, { -0.09f, -0.95f }, {  0.09f, -0.95f }, RG_PART_BODY },
    QUAD(-0.09f, -0.95f,  0.09f, -0.95f,  0.14f, -0.82f, -0.14f, -0.82f, RG_PART_BODY),
    QUAD(-0.14f, -0.82f,  0.14f, -0.82f,  0.14f,  0.45f, -0.14f,  0.45f, RG_PART_BODY),
    QUAD(-0.14f,  0.45f,  0.14f,  0.45f,  0.05f,  0.98f, -0.05f,  0.98f, RG_PART_BODY),
    /* cockpit glazing */
    QUAD(-0.08f, -0.92f,  0.08f, -0.92f,  0.11f, -0.85f, -0.11f, -0.85f, RG_PART_COCKPIT),
    /* tailplane and fin */
    QUAD(-0.05f,  0.78f, -0.50f,  0.85f, -0.50f,  0.95f, -0.05f,  0.95f, RG_PART_WING),
    QUAD( 0.05f,  0.78f,  0.05f,  0.95f,  0.50f,  0.95f,  0.50f,  0.85f, RG_PART_WING),
    QUAD(-0.025f, 0.55f,  0.025f, 0.55f,  0.025f, 1.00f, -0.025f, 1.00f, RG_PART_WING),
    /* straight, slightly tapered wing */
    QUAD(-0.14f, -0.28f, -1.33f, -0.20f, -1.33f, -0.06f, -0.14f,  0.02f, RG_PART_WING),
    QUAD( 0.14f, -0.28f,  0.14f,  0.02f,  1.33f, -0.06f,  1.33f, -0.20f, RG_PART_WING),
    /* engines, over the wing */
    NACELLE(-0.85f), NACELLE(-0.42f), NACELLE(0.42f), NACELLE(0.85f),
};
#define CARGO_TRI_COUNT (sizeof CARGO_TRIS / sizeof CARGO_TRIS[0])

#undef QUAD
#undef NACELLE

static const rg_jet_style_t CARGO_STYLE = { {
    [RG_PART_BODY]    = { 0.47f, 0.51f, 0.43f, 1.0f },   /* RAF grey-green */
    [RG_PART_WING]    = { 0.39f, 0.43f, 0.36f, 1.0f },
    [RG_PART_COCKPIT] = { 0.16f, 0.22f, 0.28f, 1.0f },
    [RG_PART_ENGINE]  = { 0.27f, 0.29f, 0.27f, 1.0f },
    [RG_PART_PROP]    = { 0.85f, 0.85f, 0.85f, 0.45f },
} };

/* Local shape coordinates -> screen pixels. */
typedef struct {
    float cx, cy, cs, sn, size, wing_scale;
} xform_t;

static SDL_Vertex xform_vertex(const xform_t *x, float lx, float ly, SDL_FColor color)
{
    lx *= x->wing_scale;
    return (SDL_Vertex){
        { x->cx + (lx * x->cs - ly * x->sn) * x->size, x->cy + (lx * x->sn + ly * x->cs) * x->size },
        color, { 0.0f, 0.0f },
    };
}

/* Append a shape's triangles to `v`, colored from `style` or all `flat`. */
static int push_shape(SDL_Vertex *v, int n, const jet_tri_t *tris, size_t count,
                      const xform_t *x, const rg_jet_style_t *style,
                      const SDL_FColor *flat, float flame)
{
    for (size_t i = 0; i < count; i++) {
        const jet_tri_t *t = &tris[i];
        if (t->part == RG_PART_FLAME && flame <= 0.0f)
            continue;
        const vec2_t *pts[3] = { &t->a, &t->b, &t->c };
        for (int k = 0; k < 3; k++) {
            float ly = pts[k]->y;
            if (t->part == RG_PART_FLAME && ly > 0.85f)
                ly = 0.85f + (ly - 0.85f) * flame;
            v[n++] = xform_vertex(x, pts[k]->x, ly, flat ? *flat : style->part[t->part]);
        }
    }
    return n;
}

static xform_t make_xform(float cx, float cy, float heading, float size, float wing_scale)
{
    return (xform_t){ cx, cy, cosf(heading), sinf(heading), size, wing_scale };
}

void rg_draw_jet(SDL_Renderer *r, const rg_jet_style_t *style, float cx, float cy,
                 float heading, float size, float wing_scale, float flame)
{
    SDL_Vertex v[JET_TRI_COUNT * 3];
    xform_t x = make_xform(cx, cy, heading, size, wing_scale);
    int n = push_shape(v, 0, JET_TRIS, JET_TRI_COUNT, &x, style, NULL, flame);
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

void rg_draw_jet_shadow(SDL_Renderer *r, float cx, float cy, float heading,
                        float size, float wing_scale, float alpha)
{
    SDL_Vertex v[JET_TRI_COUNT * 3];
    SDL_FColor c = { 0.0f, 0.0f, 0.0f, alpha };
    xform_t x = make_xform(cx, cy, heading, size, wing_scale);
    int n = push_shape(v, 0, JET_TRIS, JET_TRI_COUNT, &x, NULL, &c, 0.0f);
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

void rg_draw_cargo(SDL_Renderer *r, float cx, float cy, float heading, float size,
                   float wing_scale, float prop_phase)
{
    SDL_Vertex v[(CARGO_TRI_COUNT + 8) * 3];
    xform_t x = make_xform(cx, cy, heading, size, wing_scale);
    int n = push_shape(v, 0, CARGO_TRIS, CARGO_TRI_COUNT, &x, &CARGO_STYLE, NULL, 0.0f);

    /* Each four-blade prop is seen edge-on as a thin bar across the nacelle
     * nose; its apparent width pulses as the blades turn. */
    SDL_FColor prop = CARGO_STYLE.part[RG_PART_PROP];
    for (int i = 0; i < 4; i++) {
        float ex = CARGO_ENGINE_X[i];
        float h = 0.16f * (0.7f + 0.3f * fabsf(sinf(prop_phase + (float)i * 1.3f)));
        SDL_Vertex a = xform_vertex(&x, ex - h, -0.53f, prop);
        SDL_Vertex b = xform_vertex(&x, ex + h, -0.53f, prop);
        SDL_Vertex c = xform_vertex(&x, ex + h, -0.50f, prop);
        SDL_Vertex d = xform_vertex(&x, ex - h, -0.50f, prop);
        v[n++] = a; v[n++] = b; v[n++] = c;
        v[n++] = a; v[n++] = c; v[n++] = d;
    }
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

void rg_draw_cargo_shadow(SDL_Renderer *r, float cx, float cy, float heading,
                          float size, float wing_scale, float alpha)
{
    SDL_Vertex v[CARGO_TRI_COUNT * 3];
    SDL_FColor c = { 0.0f, 0.0f, 0.0f, alpha };
    xform_t x = make_xform(cx, cy, heading, size, wing_scale);
    int n = push_shape(v, 0, CARGO_TRIS, CARGO_TRI_COUNT, &x, NULL, &c, 0.0f);
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

/* Triangle-fan disc fading from `inner` at the center to `outer` at the rim. */
static void draw_disc(SDL_Renderer *r, float cx, float cy, float radius,
                      SDL_FColor inner, SDL_FColor outer)
{
    enum { SEGMENTS = 24 };
    SDL_Vertex v[SEGMENTS * 3];
    for (int i = 0; i < SEGMENTS; i++) {
        float a0 = 2.0f * PI * (float)i / SEGMENTS;
        float a1 = 2.0f * PI * (float)(i + 1) / SEGMENTS;
        v[i * 3 + 0] = (SDL_Vertex){ { cx, cy }, inner, { 0, 0 } };
        v[i * 3 + 1] = (SDL_Vertex){ { cx + cosf(a0) * radius, cy + sinf(a0) * radius }, outer, { 0, 0 } };
        v[i * 3 + 2] = (SDL_Vertex){ { cx + cosf(a1) * radius, cy + sinf(a1) * radius }, outer, { 0, 0 } };
    }
    SDL_RenderGeometry(r, NULL, v, SEGMENTS * 3, NULL, 0);
}

/* ---- helpers ----------------------------------------------------------- */

static float clamp01(float t)
{
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}

static float lerpf(float a, float b, float t)
{
    return a + (b - a) * t;
}

static float smoothstep(float t)
{
    t = clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

/* How fast the world is streaming past, 1 normally, up to BOOST_PEAK. */
static float air_speed(const render_game_t *rg)
{
    return 1.0f + (BOOST_PEAK - 1.0f) * rg->speed_boost;
}

/* Motion blur during a burst: how far (pixels) the ground moves during the
 * shutter. 0 at cruising speed. */
static float blur_length(const render_game_t *rg)
{
    return SCROLL_SPEED * (air_speed(rg) - 1.0f) * BLUR_SHUTTER * rg->scale;
}

/* Where the player's jet is drawn: pushed up the screen by the afterburner.
 * Purely visual; the simulation position is unchanged. */
static vec2_t player_draw_pos(const render_game_t *rg)
{
    vec2_t p = rg->game.player.pos;
    p.y -= BOOST_SURGE * rg->speed_boost;
    return p;
}

/* Camera shake offset in pixels: two layered wobbles per axis, scaled by
 * the burst so it peaks with the speed. */
static vec2_t camera_shake(const render_game_t *rg)
{
    float nuke = rg->game.nuke_flash_left / NUKE_FLASH_TIME;
    float a = SHAKE_MAX * rg->speed_boost * rg->speed_boost + NUKE_SHAKE * nuke * nuke;
    float t = (float)rg->travel * 0.35f + (float)rg->game.time;
    return (vec2_t){
        a * (sinf(t * 47.0f) + 0.6f * sinf(t * 83.0f + 1.3f)) / 1.6f,
        a * (sinf(t * 53.0f + 0.7f) + 0.6f * sinf(t * 91.0f + 2.1f)) / 1.6f,
    };
}

static vec2_t to_screen(const render_game_t *rg, vec2_t p)
{
    return (vec2_t){ rg->view.x + p.x * rg->scale, rg->view.y + p.y * rg->scale };
}

/* Shortest signed difference between two angles. */
static float angle_diff(float to, float from)
{
    float d = fmodf(to - from + PI, 2.0f * PI);
    if (d < 0.0f)
        d += 2.0f * PI;
    return d - PI;
}

/* ---- setup ------------------------------------------------------------- */

static void reset_clouds(render_game_t *rg);

void rg_reset(render_game_t *rg)
{
    rg->seed = rg->seed * 1664525u + 1013904223u;
    game_init(&rg->game, RG_WORLD_W, RG_WORLD_H, &rg->config, rg->seed);
    memset(rg->support, 0, sizeof rg->support);
    rg->fx_rng = rg->seed ^ 0xA5A5A5A5u;
    if (!rg->fx_rng)
        rg->fx_rng = 1u;
    reset_clouds(rg);
    memset(rg->fire, 0, sizeof rg->fire);
    memset(rg->explosion_last, 0, sizeof rg->explosion_last);
    rg->was_reloading = false;
    rg->last_health = rg->game.player.health;
    rg->hurt_flash = 0.0f;
    rg->speed_boost = 0.0f;
    rg->boost_override = -1.0f;
    rg->was_clear = false;
    rg->last_wave = 0;
    rg->since_wave = TITLE_HOLD;
    rg->title_alpha = 0.0f;
    memset(rg->pickup_fx, 0, sizeof rg->pickup_fx);
    rg->last_collected = 0;
    rg->boss_was_active = false;
    rg->boss_hit_flash = 0.0f;
    rg->boss_muzzle_flash = 0.0f;
    memset(rg->wreck, 0, sizeof rg->wreck);
    rg->player_bank = 0.0f;
    rg->paused = false;
}

bool rg_create(render_game_t *rg, const char *title, int win_w, int win_h, uint32_t seed)
{
    memset(rg, 0, sizeof *rg);
    rg->seed = seed ? seed : 1u;
    rg->config = game_config_for(GAME_DIFFICULTY_NORMAL);

    if (!map_init(&rg->map, RG_WORLD_W, RG_WORLD_H + 1, MAP_SIGMA, MAP_NOISE, rg->seed))
        return SDL_SetError("map_init failed");

    if (!SDL_CreateWindowAndRenderer(title, win_w, win_h, SDL_WINDOW_RESIZABLE,
                                     &rg->window, &rg->renderer))
        return false;
    SDL_SetRenderVSync(rg->renderer, 1);
    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_BLEND);

    rg->map_texture = SDL_CreateTexture(rg->renderer, SDL_PIXELFORMAT_ARGB8888,
                                        SDL_TEXTUREACCESS_STREAMING,
                                        RG_WORLD_W, RG_WORLD_H + 1);
    if (!rg->map_texture)
        return false;
    SDL_SetTextureScaleMode(rg->map_texture, SDL_SCALEMODE_NEAREST);

    /* Aircraft render here at low resolution, then scale up blocky like the
     * map. Drawing with normal blending onto a clear target leaves
     * premultiplied color, so it composites with the premultiplied mode. */
    rg->plane_layer = SDL_CreateTexture(rg->renderer, SDL_PIXELFORMAT_ARGB8888,
                                        SDL_TEXTUREACCESS_TARGET,
                                        RG_WORLD_W * PLANE_PIXELS, RG_WORLD_H * PLANE_PIXELS);
    if (!rg->plane_layer)
        return false;
    SDL_SetTextureScaleMode(rg->plane_layer, SDL_SCALEMODE_NEAREST);
    SDL_SetTextureBlendMode(rg->plane_layer, SDL_BLENDMODE_BLEND_PREMULTIPLIED);

    rg_reset(rg);
    return true;
}

void rg_destroy(render_game_t *rg)
{
    map_free(&rg->map);
    if (rg->map_texture)
        SDL_DestroyTexture(rg->map_texture);
    if (rg->plane_layer)
        SDL_DestroyTexture(rg->plane_layer);
    if (rg->renderer)
        SDL_DestroyRenderer(rg->renderer);
    if (rg->window)
        SDL_DestroyWindow(rg->window);
    memset(rg, 0, sizeof *rg);
}

/* ---- input ------------------------------------------------------------- */

void rg_handle_event(render_game_t *rg, const SDL_Event *e, game_input_t *in)
{
    (void)rg;
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && e->key.key == SDLK_R)
        in->reload = true;
}

void rg_sample_input(game_input_t *in)
{
    const bool *k = SDL_GetKeyboardState(NULL);
    in->move_x = (float)(k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) -
                 (float)(k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT]);
    in->move_y = (float)(k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]) -
                 (float)(k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]);
    in->fire_bullet = k[SDL_SCANCODE_J];
    in->fire_missile = k[SDL_SCANCODE_H];
}

/* ---- resupply plane ---------------------------------------------------- */

bool rg_support_launch(render_game_t *rg)
{
    const player_t *p = &rg->game.player;
    for (int i = 0; i < RG_MAX_SUPPORT; i++) {
        support_jet_t *s = &rg->support[i];
        if (s->phase != SUPPORT_IDLE)
            continue;
        /* Come in on the side with more room. */
        s->side = p->pos.x < RG_WORLD_W * 0.5f ? 1 : -1;
        s->start = (vec2_t){ p->pos.x + (float)s->side * (SUPPORT_DOCK_X + 15.0f),
                             RG_WORLD_H + SUPPORT_OFFSCREEN };
        s->pos = s->start;
        s->altitude = SUPPORT_LOW_ALTITUDE;
        s->heading = 0.0f;
        s->t = 0.0f;
        s->phase = SUPPORT_APPROACH;
        return true;
    }
    return false;
}

static vec2_t support_dock_point(const render_game_t *rg, const support_jet_t *s)
{
    const player_t *p = &rg->game.player;
    return (vec2_t){ p->pos.x + (float)s->side * SUPPORT_DOCK_X, p->pos.y + SUPPORT_DOCK_Y };
}

static void support_begin_depart(support_jet_t *s)
{
    s->phase = SUPPORT_DEPART;
    s->start = s->pos;
    s->t = 0.0f;
}

void rg_support_update(render_game_t *rg, support_jet_t *s, float dt, bool docking)
{
    if (s->phase == SUPPORT_IDLE)
        return;

    vec2_t before = s->pos;
    s->t += dt;

    switch (s->phase) {
    case SUPPORT_APPROACH: {
        float u = clamp01(s->t / SUPPORT_APPROACH_TIME);
        float e = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u); /* ease out */
        vec2_t dock = support_dock_point(rg, s);
        s->pos.x = lerpf(s->start.x, dock.x, e);
        s->pos.y = lerpf(s->start.y, dock.y, e);
        s->altitude = lerpf(SUPPORT_LOW_ALTITUDE, 1.0f, e);
        if (!docking)
            support_begin_depart(s);
        else if (u >= 1.0f) {
            s->phase = SUPPORT_DOCKED;
            s->t = 0.0f;
        }
        break;
    }
    case SUPPORT_DOCKED:
        s->pos = support_dock_point(rg, s);
        s->altitude = 1.0f;
        if (!docking)
            support_begin_depart(s);
        break;
    case SUPPORT_DEPART: {
        /* Quadratic Bezier: drop back and out, then sweep off the side. */
        float u = clamp01(s->t / SUPPORT_DEPART_TIME);
        float e = u * u;                                       /* ease in */
        vec2_t p0 = s->start;
        vec2_t p1 = { p0.x + (float)s->side * 20.0f, p0.y + 18.0f };
        vec2_t p2 = { s->side > 0 ? RG_WORLD_W + SUPPORT_OFFSCREEN : -SUPPORT_OFFSCREEN,
                      p0.y + 45.0f };
        float a = (1.0f - e) * (1.0f - e), b = 2.0f * (1.0f - e) * e, c = e * e;
        s->pos.x = a * p0.x + b * p1.x + c * p2.x;
        s->pos.y = a * p0.y + b * p1.y + c * p2.y;
        s->altitude = lerpf(1.0f, SUPPORT_LOW_ALTITUDE, smoothstep(u));
        if (u >= 1.0f)
            s->phase = SUPPORT_IDLE;
        break;
    }
    case SUPPORT_IDLE:
        break;
    }

    /* Aim the nose along the velocity relative to the air, so holding station
     * points forward and drifting sideways banks into a turn. */
    if (dt > 0.0f) {
        float vx = (s->pos.x - before.x) / dt;
        float vy = (s->pos.y - before.y) / dt - FLIGHT_SPEED;
        float target = atan2f(vx, -vy);
        s->heading += angle_diff(target, s->heading) * clamp01(dt * 10.0f);
    }
}

/* ---- clouds ------------------------------------------------------------ */

static uint32_t fx_u32(render_game_t *rg)
{
    uint32_t x = rg->fx_rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return rg->fx_rng = x;
}

static float fx_range(render_game_t *rg, float lo, float hi)
{
    return lo + (hi - lo) * ((float)(fx_u32(rg) >> 8) / 16777216.0f);
}

bool rg_spawn_cloud(render_game_t *rg, vec2_t pos)
{
    for (int i = 0; i < RG_MAX_CLOUDS; i++) {
        cloud_t *c = &rg->clouds[i];
        if (c->active)
            continue;
        float rx = fx_range(rg, 22.0f, 40.0f), ry = fx_range(rg, 12.0f, 22.0f);
        c->pos = pos;
        c->vel = (vec2_t){ fx_range(rg, -3.0f, 3.0f), CLOUD_SPEED };
        c->puff_count = 7 + (int)(fx_u32(rg) % (RG_CLOUD_PUFFS - 6));
        for (int k = 0; k < c->puff_count; k++) {
            /* Uniform-ish scatter in an ellipse, bigger puffs near the middle. */
            float a = fx_range(rg, 0.0f, 2.0f * PI), d = sqrtf(fx_range(rg, 0.0f, 1.0f));
            c->puffs[k] = (cloud_puff_t){
                .offset = { cosf(a) * rx * d, sinf(a) * ry * d },
                .radius = fx_range(rg, 11.0f, 19.0f) * (1.0f - 0.35f * d),
                .density = 1.0f,
            };
        }
        c->active = true;
        return true;
    }
    return false;
}

static void spawn_drop(render_game_t *rg, vec2_t pos, vec2_t vel, float life, float size)
{
    for (int i = 0; i < RG_MAX_DROPS; i++) {
        water_drop_t *d = &rg->drops[i];
        if (d->active)
            continue;
        *d = (water_drop_t){ pos, vel, life, life, size, true };
        return;
    }
}

bool rg_cloud_disturb(render_game_t *rg, vec2_t pos, float radius, vec2_t vel,
                      float rate, float drops_per_sec, float dt)
{
    bool hit = false;
    for (int i = 0; i < RG_MAX_CLOUDS; i++) {
        cloud_t *c = &rg->clouds[i];
        if (!c->active)
            continue;
        for (int k = 0; k < c->puff_count; k++) {
            cloud_puff_t *p = &c->puffs[k];
            if (p->density <= 0.0f)
                continue;
            vec2_t at = { c->pos.x + p->offset.x, c->pos.y + p->offset.y };
            float dx = pos.x - at.x, dy = pos.y - at.y;
            float reach = p->radius * 0.8f + radius;
            if (dx * dx + dy * dy > reach * reach)
                continue;

            hit = true;
            float before = p->density;
            p->density = SDL_max(0.0f, p->density - rate * dt);

            /* Spray proportional to how much cloud was knocked out, outward
             * from the intruder and dragged along with it. */
            float want = drops_per_sec * dt * (before - p->density) / SDL_max(rate * dt, 1e-6f);
            int n = (int)want + (fx_range(rg, 0.0f, 1.0f) < want - (float)(int)want);
            for (int j = 0; j < n; j++) {
                float a = fx_range(rg, 0.0f, 2.0f * PI);
                float speed = fx_range(rg, 15.0f, 55.0f);
                vec2_t v = {
                    cosf(a) * speed + vel.x * 0.2f + c->vel.x,
                    sinf(a) * speed + vel.y * 0.2f + c->vel.y,
                };
                vec2_t from = { pos.x + cosf(a) * radius, pos.y + sinf(a) * radius };
                spawn_drop(rg, from, v, fx_range(rg, 0.4f, 0.9f), fx_range(rg, 0.7f, 1.4f));
            }
        }
    }
    return hit;
}

static bool cloud_alive(const cloud_t *c)
{
    for (int k = 0; k < c->puff_count; k++)
        if (c->puffs[k].density > 0.0f)
            return true;
    return false;
}

void rg_update_clouds(render_game_t *rg, float dt)
{
    if ((rg->cloud_timer -= dt * air_speed(rg)) <= 0.0f) {
        rg_spawn_cloud(rg, (vec2_t){ fx_range(rg, 10.0f, RG_WORLD_W - 10.0f), -CLOUD_MARGIN });
        rg->cloud_timer = fx_range(rg, CLOUD_SPAWN_MIN, CLOUD_SPAWN_MAX);
    }

    for (int i = 0; i < RG_MAX_CLOUDS; i++) {
        cloud_t *c = &rg->clouds[i];
        if (!c->active)
            continue;
        c->pos.x += c->vel.x * dt;
        c->pos.y += c->vel.y * air_speed(rg) * dt;
        if (c->pos.y - CLOUD_MARGIN > RG_WORLD_H || !cloud_alive(c))
            c->active = false;
    }

    /* Everything airborne punches through: bullets in a few frames, missiles
     * faster, planes gradually as they plough through. */
    const game_t *g = &rg->game;
    for (int i = 0; i < GAME_MAX_PROJECTILES; i++) {
        const projectile_t *pr = &g->projectiles[i];
        if (!pr->active)
            continue;
        bool missile = pr->type == WEAPON_MISSILE;
        rg_cloud_disturb(rg, pr->pos, pr->radius + 0.5f, pr->vel,
                         missile ? 30.0f : 15.0f, missile ? 500.0f : 260.0f, dt);
    }
    vec2_t still = { 0.0f, -FLIGHT_SPEED };
    for (int i = 0; i < GAME_MAX_ENEMIES; i++) {
        const enemy_t *e = &g->enemies[i];
        if (e->active)
            rg_cloud_disturb(rg, e->pos, ENEMY_JET_SIZE * 0.7f, still, 3.0f, 90.0f, dt);
    }
    for (int i = 0; i < RG_MAX_SUPPORT; i++) {
        const support_jet_t *s = &rg->support[i];
        if (s->phase != SUPPORT_IDLE && s->altitude > 0.7f)
            rg_cloud_disturb(rg, s->pos, SUPPORT_SIZE * 0.8f, still, 3.0f, 120.0f, dt);
    }
    if (g->player.alive)
        rg_cloud_disturb(rg, g->player.pos, PLAYER_JET_SIZE * 0.7f, still, 3.0f, 90.0f, dt);

    for (int i = 0; i < RG_MAX_DROPS; i++) {
        water_drop_t *d = &rg->drops[i];
        if (!d->active)
            continue;
        if ((d->life -= dt) <= 0.0f) {
            d->active = false;
            continue;
        }
        float drag = clamp01(1.0f - 3.0f * dt);
        d->vel.x *= drag;
        d->vel.y = d->vel.y * drag + CLOUD_SPEED * air_speed(rg) * (1.0f - drag); /* settle into the airflow */
        d->pos.x += d->vel.x * dt;
        d->pos.y += d->vel.y * dt;
    }
}

static void reset_clouds(render_game_t *rg)
{
    memset(rg->clouds, 0, sizeof rg->clouds);
    memset(rg->drops, 0, sizeof rg->drops);
    for (int i = 0; i < 4; i++)
        rg_spawn_cloud(rg, (vec2_t){ fx_range(rg, 20.0f, RG_WORLD_W - 20.0f),
                                     fx_range(rg, 10.0f, RG_WORLD_H - 40.0f) });
    rg->cloud_timer = fx_range(rg, CLOUD_SPAWN_MIN, CLOUD_SPAWN_MAX);
}

/* ---- explosion particles ----------------------------------------------- */

static void spawn_fire(render_game_t *rg, fire_kind_t kind, vec2_t pos, vec2_t vel,
                       float life, float size)
{
    for (int i = 0; i < RG_MAX_FIRE; i++) {
        fire_particle_t *f = &rg->fire[i];
        if (f->active)
            continue;
        *f = (fire_particle_t){ pos, vel, life, life, size, kind, true };
        return;
    }
}

/* Random direction at a random speed in [lo, hi], biased outward. */
static vec2_t burst_vel(render_game_t *rg, float lo, float hi)
{
    float a = fx_range(rg, 0.0f, 2.0f * PI);
    float s = lo + (hi - lo) * sqrtf(fx_range(rg, 0.0f, 1.0f));
    return (vec2_t){ cosf(a) * s, sinf(a) * s };
}

void rg_explosion_burst(render_game_t *rg, vec2_t pos, float radius)
{
    int embers = 18 + (int)(radius * 3.5f);
    int smoke = 6 + (int)(radius * 1.2f);
    int debris = 4 + (int)(radius * 0.6f);

    /* Smoke and debris first so embers win any pool contention last. */
    for (int i = 0; i < smoke; i++) {
        vec2_t v = burst_vel(rg, 4.0f, radius * 2.2f);
        vec2_t p = { pos.x + v.x * 0.08f, pos.y + v.y * 0.08f };
        spawn_fire(rg, FIRE_SMOKE, p, v, fx_range(rg, 0.7f, 1.6f),
                   fx_range(rg, 0.12f, 0.22f) * radius + 1.0f);
    }
    for (int i = 0; i < debris; i++)
        spawn_fire(rg, FIRE_DEBRIS, pos, burst_vel(rg, radius * 3.0f, radius * 7.0f + 30.0f),
                   fx_range(rg, 0.4f, 0.9f), fx_range(rg, 0.35f, 0.7f));
    for (int i = 0; i < embers; i++)
        spawn_fire(rg, FIRE_EMBER, pos, burst_vel(rg, 10.0f, radius * 5.0f + 25.0f),
                   fx_range(rg, 0.35f, 1.1f), fx_range(rg, 0.35f, 0.85f));
}

static void update_fire(render_game_t *rg, float dt)
{
    /* A slot whose timer jumped back up was reused for a new blast. */
    for (int i = 0; i < GAME_MAX_EXPLOSIONS; i++) {
        const explosion_t *e = &rg->game.explosions[i];
        float last = rg->explosion_last[i];
        if (e->active && (last <= 0.0f || e->time_left > last))
            rg_explosion_burst(rg, e->pos, e->radius);
        rg->explosion_last[i] = e->active ? e->time_left : 0.0f;
    }

    for (int i = 0; i < RG_MAX_FIRE; i++) {
        fire_particle_t *f = &rg->fire[i];
        if (!f->active)
            continue;
        if ((f->life -= dt) <= 0.0f) {
            f->active = false;
            continue;
        }
        /* Smoke loses speed fast and hangs; embers and debris coast. The air
         * they're in moves down the screen like the clouds. */
        float k = f->kind == FIRE_SMOKE ? 4.0f : f->kind == FIRE_EMBER ? 2.2f : 1.2f;
        float drag = clamp01(1.0f - k * dt);
        f->vel.x *= drag;
        f->vel.y = f->vel.y * drag + CLOUD_SPEED * air_speed(rg) * (1.0f - drag);
        f->pos.x += f->vel.x * dt;
        f->pos.y += f->vel.y * dt;
    }
}

/* ---- power-up pickups -------------------------------------------------- */

static void spawn_pickup_fx(render_game_t *rg, powerup_type_t type)
{
    /* Labels still showing push this one down a line so they don't overlap. */
    int showing = 0;
    for (int k = 0; k < RG_MAX_PICKUP_FX; k++)
        showing += rg->pickup_fx[k].active;
    for (int k = 0; k < RG_MAX_PICKUP_FX; k++) {
        if (rg->pickup_fx[k].active)
            continue;
        rg->pickup_fx[k] = (pickup_fx_t){ rg->game.player.pos, type, 0.0f, showing, true };
        return;
    }
}

/* Show feedback for every power-up the game logged since last frame. */
static void update_pickups(render_game_t *rg, float dt)
{
    const game_t *g = &rg->game;
    int collected = g->stats.powerups_collected;
    int first = SDL_max(rg->last_collected, collected - POWERUP_LOG_SIZE);
    for (int n = first; n < collected; n++)
        spawn_pickup_fx(rg, game_pickup_type(g, n));
    rg->last_collected = collected;

    for (int k = 0; k < RG_MAX_PICKUP_FX; k++) {
        pickup_fx_t *fx = &rg->pickup_fx[k];
        if (fx->active && (fx->t += dt) >= PICKUP_FX_TIME)
            fx->active = false;
    }
}

/* ---- boss effects ------------------------------------------------------ */

/* A point on the Black Halo's wings, for smoke and wreckage. */
static vec2_t boss_wing_point(render_game_t *rg, vec2_t center)
{
    float side = fx_range(rg, -1.0f, 1.0f);
    return (vec2_t){ center.x + side * BOSS_SIZE * 0.8f,
                     center.y + fx_range(rg, -0.2f, 0.1f) * BOSS_SIZE };
}

/* Hit and muzzle flashes, the lagging health bar, smoke once enraged, and
 * the wreckage when it goes down. */
static void update_boss_fx(render_game_t *rg, float dt)
{
    const boss_t *b = &rg->game.boss;

    if (b->active) {
        if (!rg->boss_was_active) {
            rg->boss_bar_lag = 1.0f;
        } else {
            if (b->health < rg->boss_last_health)
                rg->boss_hit_flash = BOSS_HIT_FLASH;
            if (b->attacks != rg->boss_last_attacks)
                rg->boss_muzzle_flash = BOSS_MUZZLE_FLASH;
        }
        rg->boss_last_health = b->health;
        rg->boss_last_attacks = b->attacks;

        float frac = boss_health_frac(b);
        rg->boss_bar_lag = SDL_max(frac, rg->boss_bar_lag - 0.35f * dt);

        if (b->enraged && (rg->boss_smoke_timer -= dt) <= 0.0f) {
            vec2_t at = boss_wing_point(rg, b->pos);
            spawn_fire(rg, FIRE_SMOKE, at, (vec2_t){ fx_range(rg, -6.0f, 6.0f), -10.0f },
                       fx_range(rg, 0.8f, 1.4f), fx_range(rg, 2.0f, 3.5f));
            spawn_fire(rg, FIRE_EMBER, at, (vec2_t){ fx_range(rg, -15.0f, 15.0f), 10.0f },
                       fx_range(rg, 0.3f, 0.6f), 0.6f);
            rg->boss_smoke_timer = 0.05f;
        }
    } else if (rg->boss_was_active) {
        /* Destroyed: left wing, right wing and center tumble apart. */
        for (int i = 0; i < 3; i++) {
            float dir = (float)(i - 1);
            rg->wreck[i] = (boss_wreck_t){
                .pos = { b->pos.x + dir * BOSS_SIZE * 0.4f, b->pos.y },
                .vel = { dir * 18.0f + fx_range(rg, -4.0f, 4.0f), fx_range(rg, 4.0f, 12.0f) },
                .spin = dir * 1.2f + fx_range(rg, -0.4f, 0.4f),
                .piece = i,
                .active = true,
            };
        }
    }
    rg->boss_was_active = b->active;

    for (int i = 0; i < 3; i++) {
        boss_wreck_t *w = &rg->wreck[i];
        if (!w->active)
            continue;
        if ((w->t += dt) >= WRECK_TIME) {
            w->active = false;
            continue;
        }
        w->pos.x += w->vel.x * dt;
        w->pos.y += w->vel.y * dt;
        w->angle += w->spin * dt;
        if (fx_range(rg, 0.0f, 1.0f) < dt * 25.0f)
            spawn_fire(rg, FIRE_SMOKE, w->pos, (vec2_t){ 0.0f, -6.0f },
                       fx_range(rg, 0.8f, 1.5f), fx_range(rg, 2.0f, 4.0f) * (1.0f - w->t / WRECK_TIME));
    }

    if (rg->boss_hit_flash > 0.0f)
        rg->boss_hit_flash -= dt;
    if (rg->boss_muzzle_flash > 0.0f)
        rg->boss_muzzle_flash -= dt;
}

void rg_set_afterburner(render_game_t *rg, float boost)
{
    rg->boost_override = boost;
}

/* ---- update ------------------------------------------------------------ */

/* "WAVE N" fades in as the burst eases off, stays while the wave arrives,
 * then fades out. Timed from when the field went clear, so it also covers
 * the first wave at the start of a game. */
static void update_wave_title(render_game_t *rg, float dt)
{
    const game_t *g = &rg->game;
    bool clear = g->status == GAME_PLAYING && game_enemy_count(g) == 0;
    if (clear && !rg->was_clear)
        rg->clear_total = SDL_max(g->wave_delay_left, 0.01f);
    rg->was_clear = clear;
    if (g->wave != rg->last_wave) {
        rg->last_wave = g->wave;
        rg->since_wave = 0.0f;
    }
    rg->since_wave += dt;

    float target = 0.0f;
    if (clear) {
        float u = clamp01(1.0f - g->wave_delay_left / rg->clear_total);
        target = smoothstep((u - 0.35f) / 0.35f);
        rg->title_wave = g->wave + 1;
    } else if (g->status == GAME_PLAYING && g->wave >= 1 && rg->since_wave < TITLE_HOLD) {
        target = 1.0f;
        rg->title_wave = g->wave;
    }
    rg->title_alpha += (target - rg->title_alpha) * clamp01(dt * 6.0f);
}

/* Between waves the jet kicks in the afterburner: 0..1, rising fast once
 * the field is clear, holding, then easing off so the world is back to
 * cruising speed just as the next wave arrives. */
static float wave_boost_target(const game_t *g)
{
    if (g->status != GAME_PLAYING || g->wave < 1 || g->config.wave_delay <= 0.0f ||
        game_enemy_count(g) > 0)
        return 0.0f;
    float u = clamp01(1.0f - g->wave_delay_left / g->config.wave_delay);
    return smoothstep(u / 0.12f) * (1.0f - smoothstep((u - 0.45f) / 0.5f));
}

void rg_update(render_game_t *rg, const game_input_t *in, float dt)
{
    if (rg->paused || dt <= 0.0f)
        return;
    dt = SDL_min(dt, MAX_DT);

    game_t *g = &rg->game;
    game_update(g, in, dt);

    float boost = rg->boost_override >= 0.0f ? rg->boost_override : wave_boost_target(g);
    rg->speed_boost += (boost - rg->speed_boost) * clamp01(dt * 10.0f);
    float travelled = SCROLL_SPEED * air_speed(rg) * dt;
    rg->travel += travelled;
    rg->scroll += travelled;
    while (rg->scroll >= 1.0) {
        map_advance(&rg->map);
        rg->scroll -= 1.0;
    }
    update_wave_title(rg, dt);

    if (g->player.health < rg->last_health)
        rg->hurt_flash = HURT_FLASH_TIME;
    rg->last_health = g->player.health;
    if (rg->hurt_flash > 0.0f)
        rg->hurt_flash -= dt;
    rg->player_bank += (in->move_x - rg->player_bank) * clamp01(dt * 8.0f);

    bool reloading = g->player.alive && player_is_reloading(&g->player);
    if (reloading && !rg->was_reloading)
        rg_support_launch(rg);
    rg->was_reloading = reloading;
    for (int i = 0; i < RG_MAX_SUPPORT; i++)
        rg_support_update(rg, &rg->support[i], dt, reloading);

    rg_update_clouds(rg, dt);
    update_fire(rg, dt);
    update_pickups(rg, dt);
    update_boss_fx(rg, dt);
}

/* ---- render ------------------------------------------------------------ */

static void compute_view(render_game_t *rg)
{
    int out_w = 0, out_h = 0;
    SDL_GetCurrentRenderOutputSize(rg->renderer, &out_w, &out_h);
    rg->scale = SDL_min((float)out_w / RG_WORLD_W, (float)out_h / RG_WORLD_H);
    rg->view.w = rg->scale * RG_WORLD_W;
    rg->view.h = rg->scale * RG_WORLD_H;
    rg->view.x = SDL_floorf(((float)out_w - rg->view.w) * 0.5f);
    rg->view.y = SDL_floorf(((float)out_h - rg->view.h) * 0.5f);
}

/* Vertical motion blur on the map image: each texel becomes the mean of
 * itself and the `len` texels below it (where the ground is coming from, as
 * it scrolls down). A running sum per column keeps it O(pixels) whatever the
 * length; rows past the bottom repeat the last one. */
static void blur_columns(uint32_t *px, int w, int h, int len)
{
    static uint32_t col[RG_WORLD_H + 1];
    for (int x = 0; x < w; x++) {
        uint32_t sr = 0, sg = 0, sb = 0;
        for (int y = 0; y < h; y++)
            col[y] = px[y * w + x];
        for (int k = 0; k <= len; k++) {
            uint32_t c = col[k < h ? k : h - 1];
            sr += (c >> 16) & 0xFF; sg += (c >> 8) & 0xFF; sb += c & 0xFF;
        }
        uint32_t n = (uint32_t)len + 1;
        for (int y = 0; y < h; y++) {
            px[y * w + x] = 0xFF000000u | (sr / n) << 16 | (sg / n) << 8 | (sb / n);
            uint32_t out = col[y], in = col[y + len + 1 < h ? y + len + 1 : h - 1];
            sr += ((in >> 16) & 0xFF) - ((out >> 16) & 0xFF);
            sg += ((in >> 8) & 0xFF) - ((out >> 8) & 0xFF);
            sb += (in & 0xFF) - (out & 0xFF);
        }
    }
}

static void draw_map(render_game_t *rg)
{
    static uint32_t pixels[RG_WORLD_W * (RG_WORLD_H + 1)];
    map_fill_pixels(&rg->map, pixels, RG_WORLD_W * (int)sizeof pixels[0]);
    int len = (int)SDL_roundf(blur_length(rg) / rg->scale);   /* in texels */
    if (len > 0)
        blur_columns(pixels, RG_WORLD_W, RG_WORLD_H + 1, SDL_min(len, RG_WORLD_H));
    SDL_UpdateTexture(rg->map_texture, NULL, pixels, RG_WORLD_W * (int)sizeof pixels[0]);

    /* Texel row 0 is the newest row, sliding in from above the view. */
    SDL_FRect dst = { rg->view.x, rg->view.y - rg->scale * (1.0f - (float)rg->scroll),
                      rg->view.w, rg->scale * (RG_WORLD_H + 1) };
    /* Bleed past the edges by the shake so it never reveals black. */
    float nuke = rg->game.nuke_flash_left / NUKE_FLASH_TIME;
    float bleed = SHAKE_MAX * rg->speed_boost * rg->speed_boost + NUKE_SHAKE * nuke * nuke + 1.0f;
    if (bleed > 1.0f) {
        dst.x -= bleed;
        dst.w += bleed * 2.0f;
        dst.h += bleed;
    }
    SDL_RenderTexture(rg->renderer, rg->map_texture, NULL, &dst);
}

static float support_size(const render_game_t *rg, const support_jet_t *s)
{
    /* Lower means further from the camera, so smaller. */
    return SUPPORT_SIZE * rg->scale * (0.6f + 0.4f * s->altitude);
}

static float support_wing_scale(const support_jet_t *s)
{
    /* A heavy transport banks gently. */
    return 1.0f - 0.3f * fabsf(sinf(s->heading));
}

static void draw_shadows(render_game_t *rg)
{
    const game_t *g = &rg->game;
    SDL_Renderer *r = rg->renderer;
    float sx = SHADOW_X * rg->scale, sy = SHADOW_Y * rg->scale;

    for (int i = 0; i < GAME_MAX_ENEMIES; i++) {
        const enemy_t *e = &g->enemies[i];
        if (!e->active)
            continue;
        vec2_t p = to_screen(rg, e->pos);
        rg_draw_jet_shadow(r, p.x + sx, p.y + sy, PI, ENEMY_JET_SIZE * rg->scale, 1.0f, 0.3f);
    }
    for (int i = 0; i < RG_MAX_SUPPORT; i++) {
        const support_jet_t *s = &rg->support[i];
        if (s->phase == SUPPORT_IDLE)
            continue;
        vec2_t p = to_screen(rg, s->pos);
        rg_draw_cargo_shadow(r, p.x + sx * s->altitude, p.y + sy * s->altitude, s->heading,
                             support_size(rg, s), support_wing_scale(s), 0.3f);
    }
    if (g->player.alive) {
        vec2_t p = to_screen(rg, player_draw_pos(rg));
        rg_draw_jet_shadow(r, p.x + sx, p.y + sy, 0.0f, PLAYER_JET_SIZE * rg->scale,
                           1.0f - 0.3f * fabsf(rg->player_bank), 0.3f);
    }
}

static void draw_projectiles(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    float k = rg->scale;
    float flicker = 1.0f + 0.3f * sinf((float)rg->game.time * 50.0f);

    for (int i = 0; i < GAME_MAX_PROJECTILES; i++) {
        const projectile_t *pr = &rg->game.projectiles[i];
        if (!pr->active)
            continue;
        vec2_t p = to_screen(rg, pr->pos);

        if (pr->owner == OWNER_ENEMY) {
            /* Dark halo then a hot-pink core: the map has no magenta, and the
             * halo keeps the shot readable over white snow and pale rock. */
            float pulse = 1.0f + 0.15f * sinf((float)rg->game.time * 20.0f + (float)i);
            draw_disc(r, p.x, p.y, 3.2f * k * pulse, (SDL_FColor){ 1.0f, 0.1f, 0.6f, 0.35f },
                      (SDL_FColor){ 1.0f, 0.1f, 0.6f, 0.0f });
            draw_disc(r, p.x, p.y, 2.3f * k, (SDL_FColor){ 0.05f, 0.0f, 0.05f, 0.9f },
                      (SDL_FColor){ 0.05f, 0.0f, 0.05f, 0.9f });
            draw_disc(r, p.x, p.y, 1.7f * k, (SDL_FColor){ 1.0f, 0.75f, 0.9f, 1.0f },
                      (SDL_FColor){ 1.0f, 0.1f, 0.6f, 1.0f });
        } else if (pr->type == WEAPON_MISSILE) {
            draw_disc(r, p.x, p.y + 2.5f * k, 1.8f * k * flicker,
                      (SDL_FColor){ 1.0f, 0.9f, 0.4f, 0.9f }, (SDL_FColor){ 1.0f, 0.3f, 0.0f, 0.0f });
            SDL_FRect body = { p.x - 0.6f * k, p.y - 2.0f * k, 1.2f * k, 4.0f * k };
            SDL_SetRenderDrawColor(r, 235, 235, 235, 255);
            SDL_RenderFillRect(r, &body);
            SDL_FRect tip = { p.x - 0.6f * k, p.y - 2.0f * k, 1.2f * k, 1.0f * k };
            SDL_SetRenderDrawColor(r, 220, 60, 50, 255);
            SDL_RenderFillRect(r, &tip);
        } else {
            SDL_FRect b = { p.x - 0.4f * k, p.y - 1.5f * k, 0.8f * k, 3.0f * k };
            if (player_has_frenzy(&rg->game.player))
                SDL_SetRenderDrawColor(r, 225, 160, 255, 255);   /* Frenzy rounds */
            else
                SDL_SetRenderDrawColor(r, 255, 240, 120, 255);
            SDL_RenderFillRect(r, &b);
        }
    }
}

static void draw_enemies(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    float flame = 0.8f + 0.2f * sinf((float)rg->game.time * 40.0f);

    for (int i = 0; i < GAME_MAX_ENEMIES; i++) {
        const enemy_t *e = &rg->game.enemies[i];
        if (!e->active)
            continue;
        vec2_t p = to_screen(rg, e->pos);
        rg_draw_jet(r, &ENEMY_STYLE, p.x, p.y, PI, ENEMY_JET_SIZE * rg->scale, 1.0f, flame);
    }
}

/* Drawn at screen resolution over the pixelated aircraft layer. */
static void draw_enemy_health(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    for (int i = 0; i < GAME_MAX_ENEMIES; i++) {
        const enemy_t *e = &rg->game.enemies[i];
        if (!e->active)
            continue;
        vec2_t p = to_screen(rg, e->pos);
        float size = ENEMY_JET_SIZE * rg->scale;
        if (e->health < e->max_health) {
            float w = size * 1.6f, frac = (float)e->health / (float)e->max_health;
            SDL_FRect bg = { p.x - w * 0.5f, p.y - size - 6.0f, w, 3.0f };
            SDL_FRect fg = { bg.x, bg.y, w * frac, 3.0f };
            SDL_SetRenderDrawColor(r, 0, 0, 0, 180);
            SDL_RenderFillRect(r, &bg);
            SDL_SetRenderDrawColor(r, 240, 80, 60, 255);
            SDL_RenderFillRect(r, &fg);
        }
    }
}

static void draw_support_jets(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    const player_t *pl = &rg->game.player;
    float t = (float)rg->game.time;

    for (int i = 0; i < RG_MAX_SUPPORT; i++) {
        const support_jet_t *s = &rg->support[i];
        if (s->phase == SUPPORT_IDLE)
            continue;
        vec2_t p = to_screen(rg, s->pos);

        /* Ammo crates streaming across to the player while docked. */
        if (s->phase == SUPPORT_DOCKED && pl->alive) {
            vec2_t q = to_screen(rg, pl->pos);
            SDL_SetRenderDrawColor(r, 200, 230, 255, 90);
            SDL_RenderLine(r, p.x, p.y, q.x, q.y);
            for (int k = 0; k < 3; k++) {
                float f = fmodf(t * 1.5f + (float)k / 3.0f, 1.0f);
                float half = 0.6f * rg->scale;
                SDL_FRect box = { lerpf(p.x, q.x, f) - half, lerpf(p.y, q.y, f) - half,
                                  half * 2.0f, half * 2.0f };
                SDL_SetRenderDrawColor(r, 255, 220, 90, 255);
                SDL_RenderFillRect(r, &box);
            }
        }

        rg_draw_cargo(r, p.x, p.y, s->heading, support_size(rg, s),
                      support_wing_scale(s), t * 30.0f + (float)i);
    }
}

static void draw_player(render_game_t *rg)
{
    const player_t *p = &rg->game.player;
    if (!p->alive)
        return;
    vec2_t c = to_screen(rg, player_draw_pos(rg));
    float size = PLAYER_JET_SIZE * rg->scale, wings = 1.0f - 0.3f * fabsf(rg->player_bank);
    float flame = (0.9f + 0.25f * sinf((float)rg->game.time * 50.0f)) * (1.0f + 1.4f * rg->speed_boost);

    /* Afterimages trailing behind the jet while it surges. */
    if (rg->speed_boost > 0.05f) {
        for (int i = 4; i >= 1; i--) {
            rg_jet_style_t ghost = PLAYER_STYLE;
            float a = 0.28f * rg->speed_boost * (1.0f - (float)i / 5.0f);
            for (int k = 0; k < RG_PART_COUNT; k++)
                ghost.part[k].a *= a;
            rg_draw_jet(rg->renderer, &ghost, c.x, c.y + (float)i * size * 0.45f * rg->speed_boost,
                        0.0f, size, wings, 0.0f);
        }
    }
    rg_draw_jet(rg->renderer, &PLAYER_STYLE, c.x, c.y, 0.0f, size, wings, flame);
}

static void push_quad(SDL_Vertex *v, int *n, float cx, float cy, float h, SDL_FColor c)
{
    SDL_Vertex a = { { cx - h, cy - h }, c, { 0, 0 } };
    SDL_Vertex b = { { cx + h, cy - h }, c, { 0, 0 } };
    SDL_Vertex d = { { cx + h, cy + h }, c, { 0, 0 } };
    SDL_Vertex e = { { cx - h, cy + h }, c, { 0, 0 } };
    v[(*n)++] = a; v[(*n)++] = b; v[(*n)++] = d;
    v[(*n)++] = a; v[(*n)++] = d; v[(*n)++] = e;
}

/* Soft ellipse as a `segments`-triangle fan, colored `inner` at the center
 * fading to `outer` at the rim, appended to `v`. */
static void push_ellipse(SDL_Vertex *v, int *n, float cx, float cy, float rx, float ry,
                         int segments, SDL_FColor inner, SDL_FColor outer)
{
    for (int i = 0; i < segments; i++) {
        float a0 = 2.0f * PI * (float)i / (float)segments;
        float a1 = 2.0f * PI * (float)(i + 1) / (float)segments;
        v[(*n)++] = (SDL_Vertex){ { cx, cy }, inner, { 0, 0 } };
        v[(*n)++] = (SDL_Vertex){ { cx + cosf(a0) * rx, cy + sinf(a0) * ry }, outer, { 0, 0 } };
        v[(*n)++] = (SDL_Vertex){ { cx + cosf(a1) * rx, cy + sinf(a1) * ry }, outer, { 0, 0 } };
    }
}

static void push_disc(SDL_Vertex *v, int *n, float cx, float cy, float radius,
                      SDL_FColor inner, SDL_FColor outer)
{
    push_ellipse(v, n, cx, cy, radius, radius, 10, inner, outer);
}

/* Ember color by age: white-hot, then ember orange, then dull red. */
static SDL_FColor ember_color(float age, float alpha)
{
    if (age < 0.2f) {
        float u = age / 0.2f;
        return (SDL_FColor){ 1.0f, lerpf(0.95f, 0.62f, u), lerpf(0.7f, 0.12f, u), alpha };
    }
    float u = (age - 0.2f) / 0.8f;
    return (SDL_FColor){ lerpf(1.0f, 0.75f, u), lerpf(0.62f, 0.14f, u), lerpf(0.12f, 0.02f, u), alpha };
}

static void draw_explosions(render_game_t *rg)
{
    static SDL_Vertex v[RG_MAX_FIRE * 36];
    SDL_Renderer *r = rg->renderer;
    float k = rg->scale;
    int n = 0;

    /* Black smoke and debris, normal blending. */
    for (int i = 0; i < RG_MAX_FIRE; i++) {
        const fire_particle_t *f = &rg->fire[i];
        if (!f->active || f->kind == FIRE_EMBER)
            continue;
        float age = 1.0f - f->life / f->max_life;     /* 0 -> 1 */
        vec2_t p = to_screen(rg, f->pos);
        if (f->kind == FIRE_SMOKE) {
            float a = 0.8f * (1.0f - age) * clamp01(age * 8.0f);
            push_disc(v, &n, p.x, p.y, f->size * k * (0.7f + 1.5f * sqrtf(age)),
                      (SDL_FColor){ 0.03f, 0.02f, 0.02f, a }, (SDL_FColor){ 0.03f, 0.02f, 0.02f, 0.0f });
        } else {
            push_quad(v, &n, p.x, p.y, f->size * k, (SDL_FColor){ 0.02f, 0.02f, 0.02f, 1.0f - age * age });
        }
    }
    if (n > 0)
        SDL_RenderGeometry(r, NULL, v, n, NULL, 0);

    /* Embers glow: additive, each a dim halo with a hot core. */
    n = 0;
    for (int i = 0; i < RG_MAX_FIRE; i++) {
        const fire_particle_t *f = &rg->fire[i];
        if (!f->active || f->kind != FIRE_EMBER)
            continue;
        float age = 1.0f - f->life / f->max_life;
        float fade = 1.0f - age * age;
        vec2_t p = to_screen(rg, f->pos);
        float h = f->size * k * (1.0f - 0.4f * age);
        SDL_FColor glow = ember_color(age, 0.35f * fade);
        SDL_FColor edge = glow;
        edge.a = 0.0f;
        push_disc(v, &n, p.x, p.y, h * 3.5f, glow, edge);
        push_quad(v, &n, p.x, p.y, h, ember_color(age, fade));
    }

    /* A brief white-hot flash at the heart of each fresh blast. */
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
    if (n > 0)
        SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
    for (int i = 0; i < GAME_MAX_EXPLOSIONS; i++) {
        const explosion_t *e = &rg->game.explosions[i];
        if (!e->active)
            continue;
        float t = 1.0f - e->time_left / e->duration;          /* 0 -> 1 */
        if (t > 0.5f)
            continue;
        float a = 1.0f - t / 0.5f;
        vec2_t p = to_screen(rg, e->pos);
        draw_disc(r, p.x, p.y, e->radius * k * (0.3f + 0.5f * t),
                  (SDL_FColor){ 1.0f, 0.9f, 0.6f, a }, (SDL_FColor){ 1.0f, 0.45f, 0.05f, 0.0f });
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
}

static void draw_bar(SDL_Renderer *r, float x, float y, float w, float h, float frac,
                     Uint8 cr, Uint8 cg, Uint8 cb)
{
    SDL_FRect bg = { x, y, w, h };
    SDL_FRect fg = { x, y, w * clamp01(frac), h };
    SDL_SetRenderDrawColor(r, 20, 20, 24, 200);
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, cr, cg, cb, 255);
    SDL_RenderFillRect(r, &fg);
    SDL_SetRenderDrawColor(r, 200, 200, 200, 255);
    SDL_RenderRect(r, &bg);
}

static void draw_hud(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    const player_t *p = &rg->game.player;
    const SDL_Color white = { 255, 255, 255, 255 }, grey = { 170, 170, 170, 255 };
    const float pad = 10.0f, bar_w = 160.0f, bar_h = 10.0f;
    const float text_h = ui_text_height(UI_FONT_HUD), line = text_h + 6.0f;
    const float top_h = text_h + 10.0f;

    /* Top-left, under the wave bar, clear of the player at the bottom. */
    float label_w = ui_text_width(UI_FONT_HUD, "MISSILES") + 12.0f;
    float tail_w = ui_text_width(UI_FONT_HUD, "RELOADING") + 8.0f;
    SDL_FRect panel = { rg->view.x + pad - 6.0f, rg->view.y + top_h + pad,
                        label_w + bar_w + tail_w + 12.0f, line * 3.0f + 8.0f };
    SDL_SetRenderDrawColor(r, 0, 0, 0, 140);
    SDL_RenderFillRect(r, &panel);

    float x = panel.x + 6.0f, y = panel.y + 4.0f;
    float bx = x + label_w;
    float bar_y = (text_h - bar_h) * 0.5f;     /* centers bars on the text line */

    /* Health. */
    float hp = (float)p->health / (float)p->max_health;
    ui_text_draw(UI_FONT_HUD, x, y, UI_ALIGN_LEFT, white, "HEALTH");
    draw_bar(r, bx, y + bar_y, bar_w, bar_h, hp,
             (Uint8)(255 * (1.0f - hp)), (Uint8)(60 + 160 * hp), 60);
    y += line;

    /* Bullets: magazine pips, or reload progress while the resupply runs. */
    ui_text_draw(UI_FONT_HUD, x, y, UI_ALIGN_LEFT, white, "AMMO");
    if (player_has_frenzy(p)) {
        draw_bar(r, bx, y + bar_y, bar_w, bar_h, player_frenzy_left_frac(p), 190, 90, 255);
        ui_text_draw(UI_FONT_HUD, bx + bar_w + 8.0f, y, UI_ALIGN_LEFT,
                     (SDL_Color){ 210, 150, 255, 255 }, "FRENZY");
    } else if (player_is_reloading(p)) {
        draw_bar(r, bx, y + bar_y, bar_w, bar_h, player_reload_progress(p), 255, 200, 60);
        ui_text_draw(UI_FONT_HUD, bx + bar_w + 8.0f, y, UI_ALIGN_LEFT,
                     (SDL_Color){ 255, 210, 90, 255 }, "RELOADING");
    } else {
        float pip_w = bar_w / BULLET_MAG_SIZE;
        for (int i = 0; i < BULLET_MAG_SIZE; i++) {
            SDL_FRect pip = { bx + (float)i * pip_w, y + bar_y, pip_w - 1.0f, bar_h };
            if (i < p->bullets)
                SDL_SetRenderDrawColor(r, 255, 230, 110, 255);
            else
                SDL_SetRenderDrawColor(r, 60, 60, 60, 200);
            SDL_RenderFillRect(r, &pip);
        }
        ui_text_drawf(UI_FONT_HUD, bx + bar_w + 8.0f, y, UI_ALIGN_LEFT, white,
                      "%d/%d", p->bullets, BULLET_MAG_SIZE);
    }
    y += line;

    /* Missiles. */
    ui_text_draw(UI_FONT_HUD, x, y, UI_ALIGN_LEFT, white, "MISSILES");
    if (player_has_frenzy(p))
        ui_text_draw(UI_FONT_HUD, bx, y, UI_ALIGN_LEFT, (SDL_Color){ 210, 150, 255, 255 },
                     "\u221E  unlimited");
    for (int i = 0; i < MISSILE_MAG_SIZE && !player_has_frenzy(p); i++) {
        SDL_FRect m = { bx + (float)i * 14.0f, y + bar_y - 1.0f, 5.0f, bar_h + 2.0f };
        if (i < p->missiles)
            SDL_SetRenderDrawColor(r, 235, 235, 235, 255);
        else
            SDL_SetRenderDrawColor(r, 60, 60, 60, 200);
        SDL_RenderFillRect(r, &m);
    }

    /* Wave and controls along the top. */
    SDL_FRect top = { rg->view.x, rg->view.y, rg->view.w, top_h };
    SDL_SetRenderDrawColor(r, 0, 0, 0, 120);
    SDL_RenderFillRect(r, &top);
    ui_text_drawf(UI_FONT_HUD, rg->view.x + pad, rg->view.y + 5.0f, UI_ALIGN_LEFT, white,
                  "WAVE %d", rg->game.wave);
    ui_text_draw(UI_FONT_HUD, rg->view.x + rg->view.w - pad, rg->view.y + 5.0f, UI_ALIGN_RIGHT,
                 grey, "wasd move   j guns   h missile   r reload   esc menu");
}

/* Puffs grow a little and fade as they're dispersed. */
static float puff_draw_radius(const render_game_t *rg, const cloud_puff_t *p)
{
    return p->radius * rg->scale * (1.0f + 0.4f * (1.0f - p->density));
}

#define CLOUD_SEGMENTS 16
static SDL_Vertex cloud_verts[RG_MAX_CLOUDS * RG_CLOUD_PUFFS * 2 * CLOUD_SEGMENTS * 3];

static void draw_cloud_shadows(render_game_t *rg)
{
    float sx = SHADOW_X * CLOUD_SHADOW * rg->scale, sy = SHADOW_Y * CLOUD_SHADOW * rg->scale;
    int n = 0;
    for (int i = 0; i < RG_MAX_CLOUDS; i++) {
        const cloud_t *c = &rg->clouds[i];
        if (!c->active)
            continue;
        for (int k = 0; k < c->puff_count; k++) {
            const cloud_puff_t *p = &c->puffs[k];
            if (p->density <= 0.0f)
                continue;
            vec2_t at = to_screen(rg, (vec2_t){ c->pos.x + p->offset.x, c->pos.y + p->offset.y });
            float r = puff_draw_radius(rg, p);
            push_ellipse(cloud_verts, &n, at.x + sx, at.y + sy, r, r, CLOUD_SEGMENTS,
                         (SDL_FColor){ 0.0f, 0.02f, 0.06f, 0.3f * p->density },
                         (SDL_FColor){ 0.0f, 0.02f, 0.06f, 0.0f });
        }
    }
    if (n > 0)
        SDL_RenderGeometry(rg->renderer, NULL, cloud_verts, n, NULL, 0);
}

/* All clouds in one batched draw. Motion blur stretches each puff upward
 * (where it came from) by the distance it moves during the shutter, and
 * thins it in proportion so the cloud doesn't get brighter. */
static void draw_clouds(render_game_t *rg)
{
    float len = blur_length(rg) * (CLOUD_SPEED / SCROLL_SPEED);
    int n = 0;
    for (int i = 0; i < RG_MAX_CLOUDS; i++) {
        const cloud_t *c = &rg->clouds[i];
        if (!c->active)
            continue;
        /* Grey-blue undersides first, offset away from the north-west sun,
         * then the sunlit white tops over them. */
        for (int pass = 0; pass < 2; pass++) {
            for (int k = 0; k < c->puff_count; k++) {
                const cloud_puff_t *p = &c->puffs[k];
                if (p->density <= 0.0f)
                    continue;
                vec2_t at = to_screen(rg, (vec2_t){ c->pos.x + p->offset.x, c->pos.y + p->offset.y });
                float r = puff_draw_radius(rg, p);
                float stretch = len * 0.5f, thin = r / (r + stretch);
                at.y -= stretch;
                /* Edges keep some alpha so overlapping puffs read as one
                 * billowy body rather than a blur. */
                if (pass == 0)
                    push_ellipse(cloud_verts, &n, at.x + r * 0.1f, at.y + r * 0.14f,
                                 r * 1.1f, r * 1.1f + stretch, CLOUD_SEGMENTS,
                                 (SDL_FColor){ 0.70f, 0.75f, 0.84f, 0.7f * p->density * thin },
                                 (SDL_FColor){ 0.70f, 0.75f, 0.84f, 0.0f });
                else
                    push_ellipse(cloud_verts, &n, at.x - r * 0.06f, at.y - r * 0.08f,
                                 r * 0.9f, r * 0.9f + stretch, CLOUD_SEGMENTS,
                                 (SDL_FColor){ 1.0f, 1.0f, 1.0f, 0.85f * p->density * thin },
                                 (SDL_FColor){ 0.94f, 0.96f, 1.0f, 0.12f * p->density * thin });
            }
        }
    }
    if (n > 0)
        SDL_RenderGeometry(rg->renderer, NULL, cloud_verts, n, NULL, 0);
}

static void draw_drops(render_game_t *rg)
{
    static SDL_Vertex v[RG_MAX_DROPS * 6];
    int n = 0;
    for (int i = 0; i < RG_MAX_DROPS; i++) {
        const water_drop_t *d = &rg->drops[i];
        if (!d->active)
            continue;
        float t = d->life / d->max_life;               /* 1 -> 0 */
        float h = d->size * rg->scale * (0.5f + 0.5f * t);
        vec2_t p = to_screen(rg, d->pos);
        SDL_FColor col = { 0.55f + 0.4f * t, 0.8f + 0.18f * t, 1.0f, t };
        SDL_Vertex a = { { p.x - h, p.y - h }, col, { 0, 0 } };
        SDL_Vertex b = { { p.x + h, p.y - h }, col, { 0, 0 } };
        SDL_Vertex c = { { p.x + h, p.y + h }, col, { 0, 0 } };
        SDL_Vertex e = { { p.x - h, p.y + h }, col, { 0, 0 } };
        v[n++] = a; v[n++] = b; v[n++] = c;
        v[n++] = a; v[n++] = c; v[n++] = e;
    }
    if (n > 0)
        SDL_RenderGeometry(rg->renderer, NULL, v, n, NULL, 0);
}

static void draw_wave_title(render_game_t *rg)
{
    if (rg->title_alpha < 0.01f || rg->title_wave < 1)
        return;
    float a = rg->title_alpha;
    float cx = rg->view.x + rg->view.w * 0.5f, cy = rg->view.y + rg->view.h * 0.38f;
    float h = ui_text_height(UI_FONT_TITLE);
    char text[32];
    if (rg->title_wave == rg->game.config.final_wave)
        SDL_strlcpy(text, "BLACK HALO", sizeof text);
    else
        SDL_snprintf(text, sizeof text, "WAVE %d", rg->title_wave);

    /* Soft dark band behind for contrast over snow and cloud. */
    SDL_FRect band = { rg->view.x, cy - 14.0f, rg->view.w, h + 36.0f };
    SDL_SetRenderDrawColor(rg->renderer, 0, 0, 0, (Uint8)(110.0f * a));
    SDL_RenderFillRect(rg->renderer, &band);

    ui_text_draw(UI_FONT_TITLE, cx, cy, UI_ALIGN_CENTER,
                 (SDL_Color){ 255, 255, 255, (Uint8)(255.0f * a) }, text);
    /* A thin rule that draws outward as it fades in. */
    float w = ui_text_width(UI_FONT_TITLE, text) * a;
    SDL_FRect rule = { cx - w * 0.5f, cy + h + 6.0f, w, 2.0f };
    SDL_SetRenderDrawColor(rg->renderer, 255, 255, 255, (Uint8)(220.0f * a));
    SDL_RenderFillRect(rg->renderer, &rule);
}

/* Faint white streaks rushing past during a speed burst. Each has a fixed
 * column and phase; they move with the distance travelled. */
static void draw_speed_streaks(render_game_t *rg)
{
    if (rg->speed_boost < 0.02f)
        return;
    SDL_Renderer *r = rg->renderer;
    float k = rg->scale, span = RG_WORLD_H + 60.0f;
    for (int i = 0; i < STREAK_COUNT; i++) {
        uint32_t h = (uint32_t)i * 2654435761u;
        h ^= h >> 15;
        float fx = (float)(h & 0xFFFF) / 65535.0f;
        float fp = (float)(h >> 16) / 65535.0f;
        float rate = 1.4f + 1.2f * fp;                 /* nearer streaks move faster */
        float len = (14.0f + 30.0f * fp) * rg->speed_boost;
        float y = fmodf(fp * span + (float)rg->travel * rate, span) - 30.0f;
        float x = fx * RG_WORLD_W;
        SDL_SetRenderDrawColor(r, 255, 255, 255, (Uint8)(190.0f * rg->speed_boost * (0.4f + 0.6f * fp)));
        SDL_FRect streak = { rg->view.x + x * k, rg->view.y + (y - len) * k,
                             SDL_max(1.0f, 0.4f * k), len * k };
        SDL_RenderFillRect(r, &streak);
    }
}

/* Pixel-art power-up sprites, one character per texel of the aircraft layer.
 * '.' is transparent. */
static const char *const MEDKIT_SPRITE[] = {
    "......kkkk......",
    ".....kwwwwk.....",
    ".....kk..kk.....",
    ".kkkkkkkkkkkkkk.",
    "kwwwwwwwwwwwwwwk",
    "kwwwwwwrrwwwwwwk",
    "kwwwwwwrrwwwwwwk",
    "kwwwwrrrrrrwwwwk",
    "kwwwwrrrrrrwwwwk",
    "kwwwwwwrrwwwwwwk",
    "kwwwwwwrrwwwwwwk",
    "kggggggggggggggk",
    ".kkkkkkkkkkkkkk.",
};

static const char *const FIST_SPRITE[] = {
    ".kkkkkkkkkkkkk..",
    ".kwwkwwkwwkwwk..",
    ".kwwkwwkwwkwwk..",
    ".kppkppkppkppk..",
    ".kwwwwwwwwwwwwk.",
    "kkkkkkkkkwwwwwk.",
    "kwwwwwwwwkwwwwk.",
    "kppppppppkwwwwk.",
    ".kkkkkkkkwwwwwk.",
    "..kwwwwwwwwwwk..",
    "...kwwwwwwwwk...",
    "...kpwwwwwwpk...",
    "...kpwwwwwwpk...",
    "...kkkkkkkkkk...",
};

/* Sprite palette entry: characters `ch` are drawn in `color`. Palettes end
 * with a { 0 } entry. */
typedef struct {
    char ch;
    SDL_FColor color;
} sprite_ink_t;

static const sprite_ink_t MEDKIT_INKS[] = {
    { 'k', { 0.18f, 0.04f, 0.04f, 1.0f } },
    { 'w', { 0.97f, 0.97f, 0.97f, 1.0f } },
    { 'g', { 0.70f, 0.70f, 0.74f, 1.0f } },
    { 'r', { 0.92f, 0.10f, 0.12f, 1.0f } },
    { 0 }
};

static const sprite_ink_t FIST_INKS[] = {
    { 'k', { 0.22f, 0.06f, 0.32f, 1.0f } },
    { 'w', { 0.96f, 0.90f, 1.0f, 1.0f } },
    { 'p', { 0.66f, 0.42f, 0.95f, 1.0f } },
    { 0 }
};

static SDL_FColor ink_color(const sprite_ink_t *inks, char ch)
{
    for (; inks->ch; inks++)
        if (inks->ch == ch)
            return inks->color;
    return (SDL_FColor){ 1.0f, 0.0f, 1.0f, 1.0f };   /* magenta: missing ink */
}

/* Draw a sprite centered at (cx, cy), one texel per character. */
static void draw_sprite(SDL_Renderer *r, const char *const *rows, int h,
                        const sprite_ink_t *inks, float cx, float cy, float texel)
{
    static SDL_Vertex v[16 * 16 * 6];
    int n = 0, w = (int)SDL_strlen(rows[0]);
    float x0 = SDL_floorf(cx - (float)w * texel * 0.5f);
    float y0 = SDL_floorf(cy - (float)h * texel * 0.5f);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            char ch = rows[y][x];
            if (ch == '.')
                continue;
            push_quad(v, &n, x0 + ((float)x + 0.5f) * texel, y0 + ((float)y + 0.5f) * texel,
                      texel * 0.5f, ink_color(inks, ch));
        }
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

/* Radiation trefoil: yellow disc, black rim, three black blades (top-left,
 * top-right, bottom) and a black hub, turned by `spin`. */
static void draw_trefoil(SDL_Renderer *r, float cx, float cy, float radius, float spin)
{
    static SDL_Vertex v[(3 * 8 * 2 + 40) * 3];
    const SDL_FColor yellow = { 1.0f, 0.86f, 0.12f, 1.0f }, black = { 0.05f, 0.04f, 0.0f, 1.0f };
    int n = 0;
    push_ellipse(v, &n, cx, cy, radius * 1.1f, radius * 1.1f, 20, black, black);
    push_ellipse(v, &n, cx, cy, radius, radius, 20, yellow, yellow);
    float r0 = radius * 0.3f, r1 = radius * 0.88f;
    for (int b = 0; b < 3; b++) {
        float mid = -PI * 5.0f / 6.0f + (float)b * (2.0f * PI / 3.0f) + spin;
        for (int k = 0; k < 8; k++) {
            float a0 = mid - PI / 6.0f + (PI / 3.0f) * (float)k / 8.0f;
            float a1 = mid - PI / 6.0f + (PI / 3.0f) * (float)(k + 1) / 8.0f;
            SDL_FPoint i0 = { cx + cosf(a0) * r0, cy + sinf(a0) * r0 }, i1 = { cx + cosf(a1) * r0, cy + sinf(a1) * r0 };
            SDL_FPoint o0 = { cx + cosf(a0) * r1, cy + sinf(a0) * r1 }, o1 = { cx + cosf(a1) * r1, cy + sinf(a1) * r1 };
            v[n++] = (SDL_Vertex){ i0, black, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o0, black, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o1, black, { 0, 0 } };
            v[n++] = (SDL_Vertex){ i0, black, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o1, black, { 0, 0 } };
            v[n++] = (SDL_Vertex){ i1, black, { 0, 0 } };
        }
    }
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
    SDL_FColor hub = black;
    n = 0;
    push_ellipse(v, &n, cx, cy, radius * 0.2f, radius * 0.2f, 12, hub, hub);
    SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
}

static vec2_t powerup_draw_pos(const render_game_t *rg, int i)
{
    const powerup_t *pu = &rg->game.powerups[i];
    return (vec2_t){ pu->pos.x, pu->pos.y + 0.8f * sinf((float)rg->game.time * 4.0f + (float)i) };
}

/* Power-up icons, centered at screen point p; `texel` is one aircraft-layer
 * texel in pixels. */
static void draw_medkit_icon(render_game_t *rg, const powerup_t *pu, vec2_t p, float texel)
{
    (void)pu;
    draw_sprite(rg->renderer, MEDKIT_SPRITE, (int)SDL_arraysize(MEDKIT_SPRITE), MEDKIT_INKS,
                p.x, p.y, texel);
}

static void draw_fist_icon(render_game_t *rg, const powerup_t *pu, vec2_t p, float texel)
{
    (void)pu;
    draw_sprite(rg->renderer, FIST_SPRITE, (int)SDL_arraysize(FIST_SPRITE), FIST_INKS,
                p.x, p.y, texel);
}

static void draw_nuke_icon(render_game_t *rg, const powerup_t *pu, vec2_t p, float texel)
{
    (void)texel;
    draw_trefoil(rg->renderer, p.x, p.y, pu->radius * 0.85f * rg->scale,
                 (float)rg->game.time * 0.8f);
}

/* How each power-up looks: its icon, the glow, ring and label tint, and the
 * pickup feedback. */
static const struct {
    void (*draw_icon)(render_game_t *rg, const powerup_t *pu, vec2_t p, float texel);
    SDL_FColor color;
    const char *label;     /* rises off the player on pickup */
    float ring_reach;      /* pickup ring's final radius, world units */
    float ring_width;      /* pickup ring's starting width, pixels */
} POWERUP_STYLE[POWERUP_COUNT] = {
    [POWERUP_HEALTH] = { draw_medkit_icon, { 1.0f, 0.15f, 0.15f, 1.0f }, "+HEALTH", 28.0f, 3.0f },
    [POWERUP_FRENZY] = { draw_fist_icon,   { 0.72f, 0.28f, 1.0f, 1.0f }, "FRENZY!", 28.0f, 3.0f },
    [POWERUP_NUKE]   = { draw_nuke_icon,   { 1.0f, 0.85f, 0.12f, 1.0f }, "NUKE",   380.0f, 10.0f },
};

/* Icons go in the pixelated aircraft layer, under the planes. */
static void draw_powerup_icons(render_game_t *rg)
{
    float texel = rg->scale / PLANE_PIXELS;     /* one layer texel */
    for (int i = 0; i < GAME_MAX_POWERUPS; i++) {
        const powerup_t *pu = &rg->game.powerups[i];
        if (!pu->active)
            continue;
        vec2_t p = to_screen(rg, powerup_draw_pos(rg, i));
        POWERUP_STYLE[pu->type].draw_icon(rg, pu, p, texel);
    }
}

/* Soft additive glows at screen resolution, under the aircraft layer: each
 * power-up's halo and the purple Frenzy aura around the player. */
static void draw_powerup_glows(render_game_t *rg)
{
    static SDL_Vertex v[(GAME_MAX_POWERUPS + 1) * 2 * 24 * 3];
    const game_t *g = &rg->game;
    float t = (float)g->time;
    int n = 0;
    for (int i = 0; i < GAME_MAX_POWERUPS; i++) {
        const powerup_t *pu = &g->powerups[i];
        if (!pu->active)
            continue;
        vec2_t p = to_screen(rg, powerup_draw_pos(rg, i));
        SDL_FColor c = POWERUP_STYLE[pu->type].color, edge = c;
        float pulse = 0.5f + 0.5f * sinf(t * 5.0f + (float)i);
        c.a = 0.45f + 0.3f * pulse;
        edge.a = 0.0f;
        push_ellipse(v, &n, p.x, p.y, pu->radius * 2.1f * rg->scale, pu->radius * 2.1f * rg->scale,
                     24, c, edge);
        c.a = 0.5f;
        push_ellipse(v, &n, p.x, p.y, pu->radius * 1.1f * rg->scale, pu->radius * 1.1f * rg->scale,
                     24, c, edge);
    }
    if (g->player.alive && player_has_frenzy(&g->player)) {
        vec2_t p = to_screen(rg, player_draw_pos(rg));
        SDL_FColor c = POWERUP_STYLE[POWERUP_FRENZY].color, edge = c;
        /* Pulses quicken and the aura flickers as Frenzy runs out. */
        float left = player_frenzy_left_frac(&g->player);
        float pulse = 0.5f + 0.5f * sinf(t * (8.0f + 10.0f * (1.0f - left)));
        c.a = (0.35f + 0.25f * pulse) * (left < 0.2f && fmodf(t, 0.2f) < 0.08f ? 0.3f : 1.0f);
        edge.a = 0.0f;
        float rad = PLAYER_JET_SIZE * (1.6f + 0.2f * pulse) * rg->scale;
        push_ellipse(v, &n, p.x, p.y, rad, rad, 24, c, edge);
    }
    if (n == 0)
        return;
    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(rg->renderer, NULL, v, n, NULL, 0);
    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_BLEND);
}

/* Collection feedback: an expanding ring in the power-up's color (a
 * screen-wide shockwave for a nuke) and a label rising off the player. */
static void draw_pickup_fx(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    for (int k = 0; k < RG_MAX_PICKUP_FX; k++) {
        const pickup_fx_t *fx = &rg->pickup_fx[k];
        if (!fx->active)
            continue;
        float u = fx->t / PICKUP_FX_TIME;                     /* 0 -> 1 */
        float ease = 1.0f - (1.0f - u) * (1.0f - u);
        SDL_FColor c = POWERUP_STYLE[fx->type].color;
        const char *label = POWERUP_STYLE[fx->type].label;
        vec2_t p = to_screen(rg, fx->pos);

        float rad = POWERUP_STYLE[fx->type].ring_reach * rg->scale * ease;
        float thick = POWERUP_STYLE[fx->type].ring_width * (1.0f - u) + 1.0f;
        SDL_Vertex v[48 * 6];
        int n = 0;
        SDL_FColor ring = c;
        ring.a = 1.0f - u;
        for (int i = 0; i < 48; i++) {
            float a0 = 2.0f * PI * (float)i / 48.0f, a1 = 2.0f * PI * (float)(i + 1) / 48.0f;
            SDL_FPoint i0 = { p.x + cosf(a0) * rad, p.y + sinf(a0) * rad };
            SDL_FPoint i1 = { p.x + cosf(a1) * rad, p.y + sinf(a1) * rad };
            SDL_FPoint o0 = { p.x + cosf(a0) * (rad + thick), p.y + sinf(a0) * (rad + thick) };
            SDL_FPoint o1 = { p.x + cosf(a1) * (rad + thick), p.y + sinf(a1) * (rad + thick) };
            v[n++] = (SDL_Vertex){ i0, ring, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o0, ring, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o1, ring, { 0, 0 } };
            v[n++] = (SDL_Vertex){ i0, ring, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o1, ring, { 0, 0 } };
            v[n++] = (SDL_Vertex){ i1, ring, { 0, 0 } };
        }
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
        SDL_RenderGeometry(r, NULL, v, n, NULL, 0);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);

        float a = u < 0.7f ? 1.0f : 1.0f - (u - 0.7f) / 0.3f;
        float ly = p.y - (PLAYER_JET_SIZE + 6.0f + 22.0f * ease) * rg->scale
                   + (float)fx->line * (ui_text_height(UI_FONT_HEADING) + 2.0f);
        Uint8 cr = (Uint8)(255.0f * SDL_min(1.0f, c.r + 0.25f));
        Uint8 cg = (Uint8)(255.0f * SDL_min(1.0f, c.g + 0.25f));
        Uint8 cb = (Uint8)(255.0f * SDL_min(1.0f, c.b + 0.25f));
        ui_text_draw(UI_FONT_HEADING, p.x + 2.0f, ly + 2.0f, UI_ALIGN_CENTER,
                     (SDL_Color){ 0, 0, 0, (Uint8)(180.0f * a) }, label);
        ui_text_draw(UI_FONT_HEADING, p.x, ly, UI_ALIGN_CENTER,
                     (SDL_Color){ cr, cg, cb, (Uint8)(255.0f * a) }, label);
    }
}

/* Nuke flash-bang over the whole window: a blinding white-yellow wash that
 * drains to a yellow glow and fades. */
static void draw_nuke_flash(render_game_t *rg)
{
    float f = rg->game.nuke_flash_left / NUKE_FLASH_TIME;     /* 1 -> 0 */
    if (f <= 0.0f)
        return;
    int w = 0, h = 0;
    SDL_GetCurrentRenderOutputSize(rg->renderer, &w, &h);
    SDL_FRect all = { 0.0f, 0.0f, (float)w, (float)h };
    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_ADD);
    SDL_SetRenderDrawColor(rg->renderer, 255, 220, 60, (Uint8)(255.0f * f));
    SDL_RenderFillRect(rg->renderer, &all);
    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(rg->renderer, 255, 250, 220, (Uint8)(235.0f * f * f * f));
    SDL_RenderFillRect(rg->renderer, &all);
}

/* ---- the Black Halo ---------------------------------------------------- */

/*
 * A flying wing seen from above, nose down towards the player, half-span 1.
 * Split into three pieces so it can break apart when destroyed.
 */
static const jet_tri_t BOSS_RIGHT[] = {
    { { 0.00f, 0.02f }, { 0.00f, 0.50f }, { 1.00f, -0.15f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { 1.00f, -0.15f }, { 0.70f, -0.32f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { 0.70f, -0.32f }, { 0.45f, -0.18f }, RG_PART_BODY },
    { { 0.88f, -0.19f }, { 0.96f, -0.19f }, { 0.92f, -0.12f }, RG_PART_ENGINE },
};

static const jet_tri_t BOSS_LEFT[] = {
    { { 0.00f, 0.02f }, { -1.00f, -0.15f }, { 0.00f, 0.50f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { -0.70f, -0.32f }, { -1.00f, -0.15f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { -0.45f, -0.18f }, { -0.70f, -0.32f }, RG_PART_BODY },
    { { -0.88f, -0.19f }, { -0.96f, -0.19f }, { -0.92f, -0.12f }, RG_PART_ENGINE },
};

static const jet_tri_t BOSS_CENTER[] = {
    /* trailing-edge sawtooth */
    { { 0.00f, 0.02f }, { 0.45f, -0.18f }, { 0.22f, -0.38f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { 0.22f, -0.38f }, { 0.00f, -0.25f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { 0.00f, -0.25f }, { -0.22f, -0.38f }, RG_PART_BODY },
    { { 0.00f, 0.02f }, { -0.22f, -0.38f }, { -0.45f, -0.18f }, RG_PART_BODY },
    /* raised spine */
    { { 0.00f, 0.42f }, { 0.20f, 0.00f }, { 0.00f, -0.20f }, RG_PART_WING },
    { { 0.00f, 0.42f }, { 0.00f, -0.20f }, { -0.20f, 0.00f }, RG_PART_WING },
    /* red cockpit glass */
    { { 0.00f, 0.36f }, { 0.08f, 0.28f }, { 0.00f, 0.24f }, RG_PART_COCKPIT },
    { { 0.00f, 0.36f }, { 0.00f, 0.24f }, { -0.08f, 0.28f }, RG_PART_COCKPIT },
    /* four engine exhausts */
    { { 0.08f, -0.17f }, { 0.16f, -0.17f }, { 0.12f, -0.27f }, RG_PART_FLAME },
    { { -0.08f, -0.17f }, { -0.16f, -0.17f }, { -0.12f, -0.27f }, RG_PART_FLAME },
    { { 0.27f, -0.13f }, { 0.35f, -0.13f }, { 0.31f, -0.24f }, RG_PART_FLAME },
    { { -0.27f, -0.13f }, { -0.35f, -0.13f }, { -0.31f, -0.24f }, RG_PART_FLAME },
};

static const rg_jet_style_t BOSS_STYLE = { {
    [RG_PART_BODY]    = { 0.11f, 0.11f, 0.13f, 1.0f },
    [RG_PART_WING]    = { 0.19f, 0.19f, 0.23f, 1.0f },
    [RG_PART_COCKPIT] = { 0.60f, 0.06f, 0.06f, 1.0f },
    [RG_PART_FLAME]   = { 1.00f, 0.55f, 0.15f, 1.0f },
    [RG_PART_ENGINE]  = { 1.00f, 0.15f, 0.10f, 1.0f },
} };

static const struct {
    const jet_tri_t *tris;
    size_t count;
} BOSS_PIECES[3] = {
    { BOSS_LEFT, SDL_arraysize(BOSS_LEFT) },
    { BOSS_CENTER, SDL_arraysize(BOSS_CENTER) },
    { BOSS_RIGHT, SDL_arraysize(BOSS_RIGHT) },
};

/*
 * Draw some pieces of the Black Halo (bit i = BOSS_PIECES[i]) at (cx, cy)
 * pixels, `size` pixels to the wingtip. With `flat` set every triangle is
 * that color, for shadows and hit flashes. Wingtip lights blink.
 */
static void draw_boss_pieces(render_game_t *rg, unsigned pieces, float cx, float cy,
                             float angle, float size, float roll, const SDL_FColor *flat)
{
    static SDL_Vertex v[32 * 3];
    rg_jet_style_t style = BOSS_STYLE;
    xform_t x = make_xform(cx, cy, angle, size, roll);
    int n = 0;

    if (fmodf((float)rg->game.time, 1.0f) > 0.5f)
        style.part[RG_PART_ENGINE] = style.part[RG_PART_BODY];
    for (int i = 0; i < 3; i++)
        if (pieces & (1u << i))
            n = push_shape(v, n, BOSS_PIECES[i].tris, BOSS_PIECES[i].count, &x,
                           &style, flat, 1.0f);
    SDL_RenderGeometry(rg->renderer, NULL, v, n, NULL, 0);
}

/* Ring of red dashes circling the boss: the halo. */
static void draw_boss_halo(render_game_t *rg, vec2_t c, float radius, float spin, float alpha)
{
    static SDL_Vertex v[BOSS_HALO_DASHES * 4 * 6];
    SDL_FColor red = { 0.92f, 0.10f, 0.10f, alpha };
    float thick = 1.2f * rg->scale;
    int n = 0;

    for (int i = 0; i < BOSS_HALO_DASHES; i++) {
        float a0 = 2.0f * PI * (float)i / BOSS_HALO_DASHES + spin;
        for (int k = 0; k < 4; k++) {
            float s0 = a0 + 0.06f * (float)k, s1 = s0 + 0.06f;
            SDL_FPoint i0 = { c.x + cosf(s0) * radius, c.y + sinf(s0) * radius };
            SDL_FPoint i1 = { c.x + cosf(s1) * radius, c.y + sinf(s1) * radius };
            SDL_FPoint o0 = { c.x + cosf(s0) * (radius + thick), c.y + sinf(s0) * (radius + thick) };
            SDL_FPoint o1 = { c.x + cosf(s1) * (radius + thick), c.y + sinf(s1) * (radius + thick) };
            v[n++] = (SDL_Vertex){ i0, red, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o0, red, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o1, red, { 0, 0 } };
            v[n++] = (SDL_Vertex){ i0, red, { 0, 0 } };
            v[n++] = (SDL_Vertex){ o1, red, { 0, 0 } };
            v[n++] = (SDL_Vertex){ i1, red, { 0, 0 } };
        }
    }
    SDL_RenderGeometry(rg->renderer, NULL, v, n, NULL, 0);
}

/* The boss and its wreckage, in the pixelated aircraft layer. */
static void draw_boss(render_game_t *rg)
{
    const boss_t *b = &rg->game.boss;
    float size = BOSS_SIZE * rg->scale;
    float sx = SHADOW_X * 1.6f * rg->scale, sy = SHADOW_Y * 1.6f * rg->scale;
    SDL_FColor shadow = { 0.0f, 0.0f, 0.0f, 0.3f };

    for (int i = 0; i < 3; i++) {
        const boss_wreck_t *w = &rg->wreck[i];
        if (!w->active)
            continue;
        /* Falling away: shrinking, with the shadow closing in. */
        float u = w->t / WRECK_TIME;
        float k = 1.0f - 0.7f * u;
        vec2_t p = to_screen(rg, w->pos);
        SDL_FColor dark = { 0.0f, 0.0f, 0.0f, 0.3f * (1.0f - u) };
        draw_boss_pieces(rg, 1u << w->piece, p.x + sx * k, p.y + sy * k, w->angle,
                         size * k, 1.0f, &dark);
        if (u < 0.85f)
            draw_boss_pieces(rg, 1u << w->piece, p.x, p.y, w->angle, size * k, 1.0f, NULL);
    }

    if (!b->active)
        return;

    vec2_t p = to_screen(rg, b->pos);
    float roll = 1.0f - 0.12f * fabsf(cosf(b->sweep));      /* banks into each turn */
    float t = (float)rg->game.time;

    draw_boss_pieces(rg, 7u, p.x + sx, p.y + sy, 0.0f, size, roll, &shadow);
    draw_boss_halo(rg, p, BOSS_RADIUS * 1.35f * rg->scale, t * (b->enraged ? 1.6f : 0.7f),
                   b->enraged ? 0.75f + 0.25f * sinf(t * 12.0f) : 0.9f);
    draw_boss_pieces(rg, 7u, p.x, p.y, 0.0f, size, roll, NULL);
    if (rg->boss_hit_flash > 0.0f) {
        float a = 0.8f * rg->boss_hit_flash / BOSS_HIT_FLASH;
        SDL_FColor white = { 1.0f, 1.0f, 1.0f, a };
        draw_boss_pieces(rg, 7u, p.x, p.y, 0.0f, size, roll, &white);
    }
}

/* Soft red glow under the boss, brighter when enraged, and the muzzle flash
 * of each attack; additive, at screen resolution. */
static void draw_boss_glow(render_game_t *rg)
{
    const boss_t *b = &rg->game.boss;
    if (!b->active)
        return;

    static SDL_Vertex v[2 * 24 * 3];
    float t = (float)rg->game.time;
    float pulse = 0.5f + 0.5f * sinf(t * (b->enraged ? 9.0f : 3.0f));
    vec2_t p = to_screen(rg, b->pos);
    int n = 0;

    SDL_FColor c = { 1.0f, 0.1f, 0.08f, (b->enraged ? 0.35f : 0.18f) + 0.12f * pulse };
    SDL_FColor edge = { 1.0f, 0.1f, 0.08f, 0.0f };
    float r = BOSS_RADIUS * 1.9f * rg->scale;
    push_ellipse(v, &n, p.x, p.y, r, r, 24, c, edge);

    if (rg->boss_muzzle_flash > 0.0f) {
        float a = rg->boss_muzzle_flash / BOSS_MUZZLE_FLASH;
        SDL_FColor hot = { 1.0f, 0.85f, 0.6f, a }, rim = { 1.0f, 0.3f, 0.1f, 0.0f };
        float mr = BOSS_RADIUS * 0.6f * rg->scale * (1.5f - a * 0.5f);
        push_ellipse(v, &n, p.x, p.y + BOSS_RADIUS * rg->scale, mr, mr, 24, hot, rim);
    }

    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(rg->renderer, NULL, v, n, NULL, 0);
    SDL_SetRenderDrawBlendMode(rg->renderer, SDL_BLENDMODE_BLEND);
}

/* Top-center health bar while the boss is up; red edges pulse as it
 * descends into the fight. */
static void draw_boss_bar(render_game_t *rg)
{
    const boss_t *b = &rg->game.boss;
    if (!b->active)
        return;

    SDL_Renderer *r = rg->renderer;
    float t = (float)rg->game.time;
    float w = rg->view.w * 0.5f, h = 10.0f;
    float x = rg->view.x + (rg->view.w - w) * 0.5f;
    float y = rg->view.y + ui_text_height(UI_FONT_HUD) + 30.0f;
    float frac = boss_health_frac(b);

    /* While entering the bar fills up as it closes in. */
    if (b->state == BOSS_ENTERING) {
        float hold = rg->game.height * BOSS_HOLD_FRAC;
        frac *= clamp01((b->pos.y + BOSS_RADIUS) / (hold + BOSS_RADIUS));
        Uint8 a = (Uint8)(90.0f + 70.0f * sinf(t * 8.0f));
        SDL_SetRenderDrawColor(r, 255, 30, 30, a);
        for (int i = 0; i < 4; i++) {
            SDL_FRect edge = { rg->view.x + i, rg->view.y + i, rg->view.w - 2 * i, rg->view.h - 2 * i };
            SDL_RenderRect(r, &edge);
        }
    }

    ui_text_draw(UI_FONT_HUD, x, y - ui_text_height(UI_FONT_HUD) - 3.0f, UI_ALIGN_LEFT,
                 (SDL_Color){ 255, 255, 255, 255 }, "BLACK HALO");
    if (b->enraged && fmodf(t, 0.6f) < 0.4f)
        ui_text_draw(UI_FONT_HUD, x + w, y - ui_text_height(UI_FONT_HUD) - 3.0f, UI_ALIGN_RIGHT,
                     (SDL_Color){ 255, 70, 60, 255 }, "ENRAGED");

    SDL_FRect bg = { x, y, w, h };
    SDL_FRect lag = { x, y, w * (b->state == BOSS_ENTERING ? frac : rg->boss_bar_lag), h };
    SDL_FRect fill = { x, y, w * frac, h };
    SDL_SetRenderDrawColor(r, 20, 20, 24, 210);
    SDL_RenderFillRect(r, &bg);
    SDL_SetRenderDrawColor(r, 255, 235, 235, 230);
    SDL_RenderFillRect(r, &lag);
    SDL_SetRenderDrawColor(r, 220, 35, 35, 255);
    SDL_RenderFillRect(r, &fill);
    SDL_SetRenderDrawColor(r, 220, 220, 220, 255);
    SDL_RenderRect(r, &bg);
}

/* Shadows and aircraft, drawn into the low-resolution plane layer and
 * scaled up over the world rect. */
static void draw_aircraft(render_game_t *rg)
{
    SDL_Renderer *r = rg->renderer;
    SDL_FRect world = rg->view;
    float scale = rg->scale;

    SDL_SetRenderTarget(r, rg->plane_layer);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    rg->view = (SDL_FRect){ 0.0f, 0.0f, RG_WORLD_W * PLANE_PIXELS, RG_WORLD_H * PLANE_PIXELS };
    rg->scale = PLANE_PIXELS;

    draw_powerup_icons(rg);
    draw_shadows(rg);
    draw_boss(rg);
    draw_enemies(rg);
    draw_support_jets(rg);
    draw_player(rg);

    rg->view = world;
    rg->scale = scale;
    SDL_SetRenderTarget(r, NULL);
    SDL_RenderTexture(r, rg->plane_layer, NULL, &world);
    draw_enemy_health(rg);
}

void rg_draw(render_game_t *rg, bool hud)
{
    SDL_Renderer *r = rg->renderer;
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);

    compute_view(rg);
    SDL_Rect clip = { (int)rg->view.x, (int)rg->view.y, (int)rg->view.w, (int)rg->view.h };
    SDL_SetRenderClipRect(r, &clip);

    /* The world shakes; the clip, title and HUD stay put. */
    SDL_FRect steady = rg->view;
    vec2_t shake = camera_shake(rg);
    rg->view.x += shake.x;
    rg->view.y += shake.y;

    draw_map(rg);
    draw_cloud_shadows(rg);
    draw_projectiles(rg);
    draw_powerup_glows(rg);
    draw_boss_glow(rg);
    draw_aircraft(rg);
    draw_clouds(rg);
    draw_drops(rg);
    draw_speed_streaks(rg);
    draw_explosions(rg);
    draw_pickup_fx(rg);
    rg->view = steady;

    if (rg->hurt_flash > 0.0f) {
        SDL_SetRenderDrawColor(r, 255, 0, 0, (Uint8)(110.0f * rg->hurt_flash / HURT_FLASH_TIME));
        SDL_RenderFillRect(r, &rg->view);
    }

    if (hud) {
        draw_wave_title(rg);
        draw_hud(rg);
        draw_boss_bar(rg);
    }
    SDL_SetRenderClipRect(r, NULL);
    draw_nuke_flash(rg);
}
