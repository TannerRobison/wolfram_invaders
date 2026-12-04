#ifndef GAME_H
#define GAME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Game state for the space-invaders-style jet shooter flown over the map.
 *
 * Pure simulation, no rendering or SDL: the front end fills a game_input_t
 * each frame, calls game_update() with the elapsed seconds, then draws what
 * is in game_t. World units match map cells; x grows right, y grows down
 * (towards the player at the bottom). Enemies never leave the map: they
 * strafe between the side edges and stop at enemy_floor_y. Enemies,
 * projectiles and explosions live in fixed pools; a slot is in use while
 * its `active` flag is set.
 */

#define GAME_MAX_ENEMIES	64
#define GAME_MAX_PROJECTILES	256
#define GAME_MAX_EXPLOSIONS	32
#define GAME_MAX_POWERUPS	8

/* Player tuning. Times in seconds, speeds in units per second. */
#define PLAYER_MAX_HEALTH	100	/* Normal; see game_config_t */
#define PLAYER_SPEED		120.0f
#define PLAYER_RADIUS		4.0f
#define PLAYER_RELOAD_TIME	3.0f	/* refills bullets and missiles */

#define BULLET_MAG_SIZE		30
#define BULLET_DAMAGE		10
#define BULLET_SPEED		300.0f
#define BULLET_COOLDOWN		0.10f
#define BULLET_RADIUS		1.0f

#define MISSILE_MAG_SIZE	5	/* refilled by reloading */
#define MISSILE_DAMAGE		60	/* dealt to every enemy in the blast */
#define MISSILE_BLAST_RADIUS	24.0f
#define MISSILE_SPEED		180.0f
#define MISSILE_COOLDOWN	0.50f
#define MISSILE_RADIUS		2.0f

/* Power-ups: dropped by destroyed enemies, drift down, collected on touch. */
#define POWERUP_RADIUS		5.0f
#define POWERUP_FALL_SPEED	20.0f
#define POWERUP_LOG_SIZE	8	/* recent pickups kept for the front end */
#define FRENZY_DURATION		10.0f
#define FRENZY_BULLET_COOLDOWN	0.035f	/* ~3x the normal fire rate */
#define NUKE_FLASH_TIME		0.8f	/* screen flash for the front end */

/* Enemy tuning at Normal difficulty. */
#define ENEMY_MAX_HEALTH	30
#define ENEMY_RADIUS		5.0f
#define ENEMY_SWOOP_SPEED	220.0f	/* fly-in to the formation slot */
#define ENEMY_STRAFE_SPEED	40.0f	/* formation side-to-side speed */
#define ENEMY_ADVANCE_SPEED	1.5f	/* formation creep towards the player */
#define ENEMY_FLOOR_FRAC	0.65f	/* lowest enemy y, fraction of height */
#define ENEMY_FIRE_MIN		1.5f	/* random delay between enemy shots */
#define ENEMY_FIRE_MAX		4.0f
#define ENEMY_BULLET_SPEED	120.0f
#define ENEMY_BULLET_DAMAGE	10
#define ENEMY_RAM_DAMAGE	25	/* player flies into an enemy */

/* The boss, the Black Halo, replaces the formation on the final wave. */
#define BOSS_MAX_HEALTH		1500	/* Normal; scaled like enemies */
#define BOSS_RADIUS		18.0f
#define BOSS_ENTER_SPEED	40.0f	/* descent from the top edge */
#define BOSS_HOLD_FRAC		0.2f	/* fighting height, height fraction */
#define BOSS_STRAFE_RATE	0.6f	/* radians/s of the sideways sweep */
#define BOSS_FIRE_INTERVAL	1.6f	/* seconds between attacks */
#define BOSS_ENRAGE_FRAC	0.5f	/* below this health fraction... */
#define BOSS_ENRAGE_SPEEDUP	1.6f	/* ...it gets this much faster */
#define BOSS_SPREAD_SHOTS	5	/* fan attack */
#define BOSS_SPREAD_ANGLE	0.5f	/* fan half-width, radians */
#define BOSS_BURST_SHOTS	3	/* aimed attack */
#define BOSS_BURST_ANGLE	0.12f	/* gap between aimed shots, radians */
#define BOSS_NUKE_DAMAGE_FRAC	0.25f	/* a nuke takes this much max health */
#define BOSS_RAM_COOLDOWN	1.0f	/* seconds between contact hits */
#define BOSS_ESCORT_DELAY	4.0f	/* seconds to call in fresh escorts */

typedef struct {
	float x, y;
} vec2_t;

typedef enum {
	WEAPON_BULLET,
	WEAPON_MISSILE
} weapon_t;

typedef enum {
	OWNER_PLAYER,
	OWNER_ENEMY
} owner_t;

typedef struct {
	vec2_t pos;
	float radius;			/* hitbox */
	int health;
	int max_health;

	int bullets;			/* left in the magazine */
	int missiles;			/* left in the rack */
	float reload_left;		/* seconds of reload left; 0 = none */
	float bullet_cooldown_left;	/* seconds until the guns can fire */
	float missile_cooldown_left;	/* seconds until a missile can fire */
	float frenzy_left;		/* seconds of Frenzy left; 0 = none */
	bool missile_held;		/* fire_missile was down last frame */
	bool alive;
} player_t;

typedef enum {
	ENEMY_SWOOPING,			/* flying in fast towards `target` */
	ENEMY_IN_FORMATION		/* strafing, slowly advancing */
} enemy_state_t;

typedef struct {
	vec2_t pos;
	vec2_t target;			/* formation slot the swoop heads for */
	float radius;
	int health;
	int max_health;
	float fire_left;		/* seconds until this enemy shoots */
	enemy_state_t state;
	bool active;
} enemy_t;

typedef enum {
	BOSS_ENTERING,			/* descending to its fighting height */
	BOSS_FIGHTING			/* sweeping and attacking */
} boss_state_t;

typedef struct {
	vec2_t pos;
	float radius;
	int health;
	int max_health;
	boss_state_t state;
	bool enraged;			/* below BOSS_ENRAGE_FRAC health */
	float sweep;			/* phase of the side-to-side sweep */
	float fire_left;		/* seconds until the next attack */
	int attacks;			/* count; even = fan, odd = aimed */
	float ram_cooldown_left;	/* seconds until contact hurts again */
	float escort_left;		/* seconds until escorts arrive */
	bool active;
} boss_t;

typedef struct {
	vec2_t pos;
	vec2_t vel;
	float radius;
	weapon_t type;
	owner_t owner;
	bool active;
} projectile_t;

/*
 * Short-lived blast left for the front end to draw: missile impacts and
 * destroyed enemies. Damage is already applied when it appears.
 */
typedef struct {
	vec2_t pos;
	float radius;
	float time_left;
	float duration;
	bool active;
} explosion_t;

/*
 * One frame of player intent. move_* are in [-1, 1]; fire_* are held
 * buttons (auto-fire at the weapon's cooldown, except missiles during
 * Frenzy, which fire once per press); reload is a press.
 */
typedef struct {
	float move_x, move_y;
	bool fire_bullet;
	bool fire_missile;
	bool reload;
} game_input_t;

/*
 * To add a power-up: an entry here, its name and drop odds in powerup_info[]
 * (game.c), its effect in game_apply_powerup(), and its look in
 * POWERUP_STYLE[] (render_game.c).
 */
typedef enum {
	POWERUP_HEALTH,			/* restores full health */
	POWERUP_FRENZY,			/* rapid, unlimited guns and missiles */
	POWERUP_NUKE,			/* destroys enemies, hurts the boss */
	POWERUP_COUNT
} powerup_type_t;

typedef struct {
	vec2_t pos;
	float radius;
	powerup_type_t type;
	bool active;
} powerup_t;

typedef enum {
	GAME_DIFFICULTY_EASY,
	GAME_DIFFICULTY_NORMAL,
	GAME_DIFFICULTY_HARD,
	GAME_DIFFICULTY_COUNT
} game_difficulty_t;

/*
 * Settings fixed for one game, e.g. chosen in a menu. Start from
 * game_config_for() and override fields as needed. Scales multiply the
 * Normal tuning #defines above.
 */
typedef struct {
	game_difficulty_t difficulty;
	int player_max_health;
	float enemy_health_scale;
	float enemy_damage_scale;	/* enemy bullets and ramming */
	float enemy_fire_rate_scale;	/* >1 shoots more often */
	float wave_delay;		/* seconds from clear to next wave */
	float powerup_drop_chance;	/* 0..1 per enemy the player destroys */
	int final_wave;			/* boss wave; 0 = endless, no boss */
	int boss_escort_cols;		/* escort formation; 0 = boss alone */
	int boss_escort_rows;
} game_config_t;

/* Outside GAME_PLAYING, game_update() only fades explosions. */
typedef enum {
	GAME_PLAYING,
	GAME_OVER,			/* player destroyed */
	GAME_WON			/* boss (final wave) destroyed */
} game_status_t;

/* Running totals for a results screen. */
typedef struct {
	int waves_cleared;
	int enemies_killed;
	int bullets_fired;
	int bullets_hit;		/* bullets that struck an enemy */
	int missiles_fired;
	int powerups_collected;
	int damage_taken;
	float time_survived;		/* seconds in GAME_PLAYING */
} game_stats_t;

typedef struct {
	float width, height;		/* play area in world units */
	game_config_t config;
	game_status_t status;
	game_stats_t stats;

	player_t player;
	enemy_t enemies[GAME_MAX_ENEMIES];
	boss_t boss;
	projectile_t projectiles[GAME_MAX_PROJECTILES];
	explosion_t explosions[GAME_MAX_EXPLOSIONS];
	powerup_t powerups[GAME_MAX_POWERUPS];
	powerup_type_t powerup_log[POWERUP_LOG_SIZE]; /* see game_pickup_type() */
	float nuke_flash_left;		/* seconds of nuke flash left */

	int wave;			/* current wave; 0 before the first */
	float wave_delay_left;		/* seconds to next wave once clear */
	bool waves_held;		/* countdown paused for dialogue */
	float formation_dir;		/* +1 strafing right, -1 left */
	float enemy_floor_y;		/* lowest y an enemy center may reach */
	double time;			/* seconds simulated */
	uint32_t rng;
} game_t;

/* Preset settings for a difficulty. Out-of-range values give Normal. */
game_config_t game_config_for(game_difficulty_t d);

/* "Easy", "Normal" or "Hard", for menus. */
const char *game_difficulty_name(game_difficulty_t d);

/*
 * Reset to a fresh game: player centered near the bottom, no enemies yet;
 * the first wave arrives after a short delay. `cfg` may be NULL for Normal.
 */
void game_init(game_t *g, float width, float height, const game_config_t *cfg,
	       uint32_t seed);

/*
 * Advance the simulation by `dt` seconds, including spawning the next wave
 * once the field has been clear for config.wave_delay and collecting
 * power-ups the player touches. To pause, don't call.
 */
void game_update(game_t *g, const game_input_t *in, float dt);

/*
 * Hold or release the countdown to the next wave. While held, play goes on
 * (movement, firing, enemies still on screen) but no new wave spawns; on
 * release the remaining delay runs as normal. Destroying the boss still
 * wins while held.
 */
void game_hold_waves(game_t *g, bool hold);

/*
 * Fire one shot if allowed (alive, not reloading, off that weapon's
 * cooldown, ammo left). Emptying the magazine starts a reload. During
 * Frenzy nothing uses ammo and reloads can't start. Returns true if a shot
 * was fired.
 */
bool player_fire(game_t *g, weapon_t w);

/* Start a reload if not already reloading and either weapon isn't full. */
bool player_reload(player_t *p);

bool player_is_reloading(const player_t *p);

/* 0..1 progress of the current reload, for a reload bar; 0 if none. */
float player_reload_progress(const player_t *p);

/*
 * Spawn one enemy just above the top edge at a random x; it swoops in to
 * `target` (clamped inside the map and above the floor) then joins the
 * formation. Returns NULL if the pool is full.
 */
enemy_t *game_spawn_enemy(game_t *g, vec2_t target);

/*
 * Spawn a cols x rows formation centered near the top of the play area.
 * game_update() calls this for each wave; call it directly only for extra
 * enemies. Returns the number spawned.
 */
int game_spawn_wave(game_t *g, int cols, int rows);

/* Number of enemies alive, including the boss. */
int game_enemy_count(const game_t *g);

/*
 * Bring in the boss: it descends from the top edge, then sweeps and
 * attacks. If the config gives it escorts, a formation flies in below it
 * and is replaced BOSS_ESCORT_DELAY after the last escort dies; any left
 * when the boss is destroyed go down with it. game_update() calls this on
 * the final wave. Returns NULL if one is already active.
 */
boss_t *game_spawn_boss(game_t *g);

/* 0..1 of the boss's health left, for a health bar; 0 if no boss. */
float boss_health_frac(const boss_t *b);

/*
 * Drop a power-up at `pos`; it drifts down until collected or off the
 * bottom edge. Returns NULL if the pool is full.
 */
powerup_t *game_spawn_powerup(game_t *g, powerup_type_t type, vec2_t pos);

/*
 * Apply a power-up's effect immediately, as if the player collected it.
 * Counts towards stats.powerups_collected. No effect if the player is dead.
 */
void game_apply_powerup(game_t *g, powerup_type_t type);

/*
 * Type of the nth power-up collected this game, n counting from 0 up to
 * stats.powerups_collected - 1. Only the last POWERUP_LOG_SIZE are kept.
 */
powerup_type_t game_pickup_type(const game_t *g, int n);

bool player_has_frenzy(const player_t *p);

/* 0..1 of Frenzy time left, for a HUD bar; 0 if inactive. */
float player_frenzy_left_frac(const player_t *p);

/* "Health", "Frenzy" or "Nuke", for HUD text. */
const char *powerup_name(powerup_type_t type);

#endif /* GAME_H */
