#ifndef RENDER_GAME_H
#define RENDER_GAME_H

#include <stdbool.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#include "game.h"
#include "map.h"

/*
 * SDL3 front end for game.h: draws the jets, projectiles, explosions and HUD
 * over the scrolling Rule 30 terrain from map.h, turns keyboard input into a
 * game_input_t.
 *
 * World units are map cells; the play area is RG_WORLD_W x RG_WORLD_H and is
 * scaled to fit the window. When the player starts a reload a C-130K cargo
 * plane climbs up from below to fly beside them for the reload, then descends
 * and peels off the side of the map.
 */

#define RG_WORLD_W        300
#define RG_WORLD_H        200
#define RG_MAX_SUPPORT    4

/* Colors for the parts of a jet; see rg_draw_jet(). */
typedef enum {
    RG_PART_BODY,
    RG_PART_WING,
    RG_PART_COCKPIT,
    RG_PART_FLAME,
    RG_PART_ENGINE,    /* cargo plane nacelles */
    RG_PART_PROP,      /* cargo plane propellers */
    RG_PART_COUNT
} rg_part_t;

typedef struct {
    SDL_FColor part[RG_PART_COUNT];
} rg_jet_style_t;

typedef enum {
    SUPPORT_IDLE,
    SUPPORT_APPROACH,  /* climbing up from below to the player's wing */
    SUPPORT_DOCKED,    /* holding beside the player while the reload runs */
    SUPPORT_DEPART     /* descending and sweeping off the side of the map */
} support_phase_t;

typedef struct {
    support_phase_t phase;
    float t;               /* seconds in the current phase */
    int side;              /* -1 left of the player, +1 right */
    vec2_t pos;            /* world units */
    vec2_t start;          /* where the current phase started */
    float altitude;        /* 0..1, 1 = the player's altitude */
    float heading;         /* radians, 0 = nose up the screen */
} support_jet_t;

/* Decorative clouds: no gameplay effect. Each is a cluster of soft puffs;
 * anything flying through a puff thins it out and throws off water drops. */
#define RG_MAX_CLOUDS     10
#define RG_CLOUD_PUFFS    12
#define RG_MAX_DROPS      768

typedef struct {
    vec2_t offset;         /* from the cloud's center, world units */
    float radius;
    float density;         /* 1 = full, 0 = dissipated */
} cloud_puff_t;

typedef struct {
    vec2_t pos;
    vec2_t vel;
    cloud_puff_t puffs[RG_CLOUD_PUFFS];
    int puff_count;
    bool active;
} cloud_t;

typedef struct {
    vec2_t pos;
    vec2_t vel;
    float life;            /* seconds left */
    float max_life;
    float size;            /* world units */
    bool active;
} water_drop_t;

/* One of the Black Halo's three pieces falling away after it's destroyed. */
typedef struct {
    vec2_t pos;
    vec2_t vel;
    float angle;
    float spin;            /* radians per second */
    float t;               /* seconds since the kill */
    int piece;             /* 0 left wing, 1 center, 2 right wing */
    bool active;
} boss_wreck_t;

/* Feedback after collecting a power-up. */
#define RG_MAX_PICKUP_FX  6

typedef struct {
    vec2_t pos;            /* where it was collected */
    powerup_type_t type;
    float t;               /* seconds since collected */
    int line;              /* label row, below labels already showing */
    bool active;
} pickup_fx_t;

/* Explosion particles: glowing embers over black smoke and debris. */
#define RG_MAX_FIRE       1536

typedef enum {
    FIRE_EMBER,            /* additive glow, white-hot -> orange -> red */
    FIRE_SMOKE,            /* black, billows and grows */
    FIRE_DEBRIS            /* small black chunks thrown fast */
} fire_kind_t;

typedef struct {
    vec2_t pos;
    vec2_t vel;
    float life;            /* seconds left */
    float max_life;
    float size;            /* world units (half-width) */
    fire_kind_t kind;
    bool active;
} fire_particle_t;

typedef struct {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *map_texture;     /* RG_WORLD_W x (RG_WORLD_H + 1) */
    SDL_Texture *plane_layer;     /* low-res render target for aircraft */

    fire_particle_t fire[RG_MAX_FIRE];
    float explosion_last[GAME_MAX_EXPLOSIONS]; /* time_left seen last frame, 0 if free */

    cloud_t clouds[RG_MAX_CLOUDS];
    water_drop_t drops[RG_MAX_DROPS];
    float cloud_timer;            /* seconds until the next cloud drifts in */
    uint32_t fx_rng;

    map_t map;
    double scroll;                /* fraction of the next map row scrolled in */

    game_t game;
    game_config_t config;         /* used by rg_reset(); a menu can change it */
    support_jet_t support[RG_MAX_SUPPORT];
    bool was_reloading;

    int last_health;
    float hurt_flash;             /* seconds of red flash left */
    float speed_boost;            /* 0..1 between-wave burst, smoothed */
    float boost_override;         /* <0: bursts follow the waves; else forced, see rg_set_afterburner() */
    double travel;                /* world units scrolled, drives speed streaks */

    /* Power-up pickup feedback. */
    int last_collected;           /* stats.powerups_collected last frame */
    pickup_fx_t pickup_fx[RG_MAX_PICKUP_FX];

    /* Black Halo presentation. */
    bool boss_was_active;
    int boss_last_health;
    int boss_last_attacks;
    float boss_hit_flash;         /* seconds of white hit flash left */
    float boss_muzzle_flash;      /* seconds of muzzle flash left */
    float boss_bar_lag;           /* health bar trail, eases down to the health */
    float boss_smoke_timer;
    boss_wreck_t wreck[3];

    /* Wave title ("WAVE N") between and at the start of waves. */
    int title_wave;
    float title_alpha;
    int last_wave;
    float since_wave;             /* seconds since game.wave last changed */
    bool was_clear;               /* field was empty of enemies last frame */
    float clear_total;            /* wave_delay_left when the field went clear */
    float player_bank;            /* -1..1, smoothed from move_x */
    bool paused;                  /* rg_update() does nothing while set */
    uint32_t seed;

    /* Recomputed every frame by rg_render(). */
    SDL_FRect view;               /* play area on screen, pixels */
    float scale;                  /* pixels per world unit */
} render_game_t;

/* Create the window, renderer and map and start a game. Returns false with
 * SDL_GetError() set on failure; call rg_destroy() either way.
 * SDL_Init(SDL_INIT_VIDEO) must already have succeeded. */
bool rg_create(render_game_t *rg, const char *title, int win_w, int win_h, uint32_t seed);

void rg_destroy(render_game_t *rg);

/* Start a new game on the current map with rg->config. */
void rg_reset(render_game_t *rg);

/* Handle one gameplay event: sets in->reload on an R press. Quitting,
 * pausing and menus are handled by menu.c. */
void rg_handle_event(render_game_t *rg, const SDL_Event *e, game_input_t *in);

/* Fill the held-key parts of `in` (movement, fire) from the keyboard. */
void rg_sample_input(game_input_t *in);

/* Advance map scroll, game simulation and the resupply planes. */
void rg_update(render_game_t *rg, const game_input_t *in, float dt);

/* Force the between-wave speed burst to `boost` (0..1), e.g. for a cutscene;
 * a negative value hands it back to the waves. */
void rg_set_afterburner(render_game_t *rg, float boost);

/* Draw the frame (map, aircraft, clouds, effects and, if `hud`, the HUD)
 * without presenting, so a menu can draw over it. Needs ui_text_init(). */
void rg_draw(render_game_t *rg, bool hud);

/* Start a resupply plane toward the player. Called by rg_update() whenever a
 * reload begins. Returns false if every support slot is busy. */
bool rg_support_launch(render_game_t *rg);

/* Advance one resupply plane. `docking` is true while the player is alive and
 * reloading; once it goes false a docked or approaching jet departs. */
void rg_support_update(render_game_t *rg, support_jet_t *s, float dt, bool docking);

/* Throw out embers, smoke and debris for a blast of `radius` world units.
 * rg_update() calls this for every new explosion in the game. */
void rg_explosion_burst(render_game_t *rg, vec2_t pos, float radius);

/* Add one cloud with its center at `pos`. Returns false if all slots are busy. */
bool rg_spawn_cloud(render_game_t *rg, vec2_t pos);

/* Drift clouds, spawn new ones above the view, let bullets and planes
 * disperse them and advance the water drops. Called by rg_update(). */
void rg_update_clouds(render_game_t *rg, float dt);

/* Thin every puff overlapping a circle at `pos` by `rate` density per second
 * and spray drops away from it, carried along with `vel`. Returns true if it
 * touched any cloud. */
bool rg_cloud_disturb(render_game_t *rg, vec2_t pos, float radius, vec2_t vel,
                      float rate, float drops_per_sec, float dt);

/* Draw a jet centered at (cx, cy) pixels. `size` is half its length in
 * pixels, `heading` radians with 0 = nose up, `wing_scale` 0..1 narrows the
 * wings to suggest banking, `flame` scales the exhaust (0 = none). */
void rg_draw_jet(SDL_Renderer *r, const rg_jet_style_t *style, float cx, float cy,
                 float heading, float size, float wing_scale, float flame);

/* Flat dark silhouette of the same jet, for its shadow on the ground. */
void rg_draw_jet_shadow(SDL_Renderer *r, float cx, float cy, float heading,
                        float size, float wing_scale, float alpha);

/* Draw the C-130K resupply plane; parameters as rg_draw_jet(). `prop_phase`
 * (radians, keep increasing it) animates the four propellers. */
void rg_draw_cargo(SDL_Renderer *r, float cx, float cy, float heading, float size,
                   float wing_scale, float prop_phase);

void rg_draw_cargo_shadow(SDL_Renderer *r, float cx, float cy, float heading,
                          float size, float wing_scale, float alpha);

#endif /* RENDER_GAME_H */
