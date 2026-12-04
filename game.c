#include "game.h"

#include <math.h>
#include <string.h>

#define ENEMY_DEATH_BLAST	8.0f
#define EXPLOSION_DURATION	0.4f
#define WAVE_SPACING_X		20.0f
#define WAVE_SPACING_Y		16.0f
#define FIRST_WAVE_DELAY	1.0f
#define WAVE_MAX_COLS		12
#define WAVE_MAX_ROWS		4
#define NUKE_BLAST		14.0f
#define BOSS_DEATH_BLASTS	6

/* xorshift32, same generator the backend uses for random rows. */
static uint32_t next_u32(uint32_t *s)
{
	uint32_t x = *s;
	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	return *s = x;
}

static float rand_range(uint32_t *s, float lo, float hi)
{
	return lo + (hi - lo) * ((float)(next_u32(s) >> 8) / 16777216.0f);
}

static float clampf(float v, float lo, float hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

static bool circles_overlap(vec2_t a, float ra, vec2_t b, float rb)
{
	float dx = a.x - b.x, dy = a.y - b.y, r = ra + rb;
	return dx * dx + dy * dy <= r * r;
}

static bool out_of_bounds(const game_t *g, vec2_t p, float margin)
{
	return p.x < -margin || p.x > g->width + margin || p.y < -margin ||
	       p.y > g->height + margin;
}

static int min_int(int a, int b)
{
	return a < b ? a : b;
}

static int max_int(int a, int b)
{
	return a > b ? a : b;
}

static int scale_int(int base, float scale)
{
	return (int)lroundf((float)base * scale);
}

game_config_t game_config_for(game_difficulty_t d)
{
	switch (d) {
	case GAME_DIFFICULTY_EASY:
		return (game_config_t){
			.difficulty = d,
			.player_max_health = 150,
			.enemy_health_scale = 0.65f,
			.enemy_damage_scale = 0.6f,
			.enemy_fire_rate_scale = 0.7f,
			.wave_delay = 2.5f,
			.powerup_drop_chance = 0.12f,
			.final_wave = 5,
			.boss_escort_cols = 0,
			.boss_escort_rows = 0,
		};
	case GAME_DIFFICULTY_HARD:
		return (game_config_t){
			.difficulty = d,
			.player_max_health = 75,
			.enemy_health_scale = 1.35f,
			.enemy_damage_scale = 1.5f,
			.enemy_fire_rate_scale = 1.4f,
			.wave_delay = 1.0f,
			.powerup_drop_chance = 0.05f,
			.final_wave = 20,
			.boss_escort_cols = 8,
			.boss_escort_rows = 2,
		};
	default:
		return (game_config_t){
			.difficulty = GAME_DIFFICULTY_NORMAL,
			.player_max_health = PLAYER_MAX_HEALTH,
			.enemy_health_scale = 1.0f,
			.enemy_damage_scale = 1.0f,
			.enemy_fire_rate_scale = 1.0f,
			.wave_delay = 1.5f,
			.powerup_drop_chance = 0.08f,
			.final_wave = 10,
			.boss_escort_cols = 6,
			.boss_escort_rows = 1,
		};
	}
}

const char *game_difficulty_name(game_difficulty_t d)
{
	switch (d) {
	case GAME_DIFFICULTY_EASY:
		return "Easy";
	case GAME_DIFFICULTY_HARD:
		return "Hard";
	default:
		return "Normal";
	}
}

void game_init(game_t *g, float width, float height, const game_config_t *cfg,
	       uint32_t seed)
{
	memset(g, 0, sizeof *g);
	g->width = width;
	g->height = height;
	g->config = cfg ? *cfg : game_config_for(GAME_DIFFICULTY_NORMAL);
	g->status = GAME_PLAYING;
	g->rng = seed ? seed : 0x9E3779B9u;
	g->wave_delay_left = FIRST_WAVE_DELAY;
	g->formation_dir = 1.0f;
	g->enemy_floor_y = height * ENEMY_FLOOR_FRAC;

	player_t *p = &g->player;
	p->pos = (vec2_t){ width * 0.5f, height - 4.0f * PLAYER_RADIUS };
	p->radius = PLAYER_RADIUS;
	p->max_health = max_int(g->config.player_max_health, 1);
	p->health = p->max_health;
	p->bullets = BULLET_MAG_SIZE;
	p->missiles = MISSILE_MAG_SIZE;
	p->alive = true;
}

/* ---- pools ------------------------------------------------------------- */

static projectile_t *spawn_projectile(game_t *g, vec2_t pos, vec2_t vel,
				      weapon_t type, owner_t owner)
{
	for (size_t i = 0; i < GAME_MAX_PROJECTILES; i++) {
		projectile_t *pr = &g->projectiles[i];
		if (pr->active)
			continue;
		*pr = (projectile_t){
			.pos = pos,
			.vel = vel,
			.type = type,
			.owner = owner,
			.active = true,
			.radius = type == WEAPON_MISSILE ? MISSILE_RADIUS
							 : BULLET_RADIUS,
		};
		return pr;
	}
	return NULL;
}

static void spawn_explosion(game_t *g, vec2_t pos, float radius)
{
	for (size_t i = 0; i < GAME_MAX_EXPLOSIONS; i++) {
		explosion_t *e = &g->explosions[i];
		if (e->active)
			continue;
		*e = (explosion_t){ pos, radius, EXPLOSION_DURATION,
				    EXPLOSION_DURATION, true };
		return;
	}
}

static float enemy_fire_delay(game_t *g)
{
	float rate = fmaxf(g->config.enemy_fire_rate_scale, 0.01f);

	return rand_range(&g->rng, ENEMY_FIRE_MIN, ENEMY_FIRE_MAX) / rate;
}

enemy_t *game_spawn_enemy(game_t *g, vec2_t target)
{
	target.x = clampf(target.x, ENEMY_RADIUS, g->width - ENEMY_RADIUS);
	target.y = clampf(target.y, ENEMY_RADIUS, g->enemy_floor_y);

	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
		enemy_t *e = &g->enemies[i];
		if (e->active)
			continue;
		*e = (enemy_t){
			.pos = { rand_range(&g->rng, ENEMY_RADIUS,
					    g->width - ENEMY_RADIUS),
				 -ENEMY_RADIUS },
			.target = target,
			.state = ENEMY_SWOOPING,
			.radius = ENEMY_RADIUS,
			.fire_left = enemy_fire_delay(g),
			.active = true,
		};
		float scale = g->config.enemy_health_scale;
		int hp = scale_int(ENEMY_MAX_HEALTH, scale);

		e->max_health = max_int(hp, 1);
		e->health = e->max_health;
		return e;
	}
	return NULL;
}

/* Formation centered horizontally with its top row at `top`. */
static int spawn_formation(game_t *g, int cols, int rows, float top)
{
	float x0 = g->width * 0.5f - (float)(cols - 1) * WAVE_SPACING_X * 0.5f;
	int spawned = 0;

	for (int r = 0; r < rows; r++) {
		for (int c = 0; c < cols; c++) {
			vec2_t pos = { x0 + (float)c * WAVE_SPACING_X,
				       top + (float)r * WAVE_SPACING_Y };

			if (game_spawn_enemy(g, pos))
				spawned++;
		}
	}
	return spawned;
}

int game_spawn_wave(game_t *g, int cols, int rows)
{
	return spawn_formation(g, cols, rows, ENEMY_RADIUS * 2.0f);
}

/* Regular enemies only. */
static int count_enemies(const game_t *g)
{
	int n = 0;

	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++)
		n += g->enemies[i].active;
	return n;
}

int game_enemy_count(const game_t *g)
{
	return count_enemies(g) + g->boss.active;
}

void game_hold_waves(game_t *g, bool hold)
{
	g->waves_held = hold;
}

/* Waves grow a column each time and a row every other time, up to a cap. */
static void update_waves(game_t *g, float dt)
{
	if (game_enemy_count(g) > 0)
		return;
	if (g->wave > g->stats.waves_cleared)
		g->stats.waves_cleared = g->wave;
	if (g->config.final_wave > 0 &&
	    g->stats.waves_cleared >= g->config.final_wave) {
		g->status = GAME_WON;
		return;
	}
	if (g->waves_held || (g->wave_delay_left -= dt) > 0.0f)
		return;

	g->wave++;
	g->wave_delay_left = g->config.wave_delay;
	if (g->wave == g->config.final_wave) {
		game_spawn_boss(g);
		return;
	}

	int cols = min_int(5 + g->wave, WAVE_MAX_COLS);
	int rows = min_int(1 + g->wave / 2, WAVE_MAX_ROWS);
	game_spawn_wave(g, cols, rows);
}

/* ---- power-ups --------------------------------------------------------- */

/* Everything about a power-up but its effect, which is in
 * game_apply_powerup(). Weights are relative drop odds. */
static const struct {
	const char *name;
	int weight;
	int boss_weight;		/* while the boss is up */
} powerup_info[POWERUP_COUNT] = {
	[POWERUP_HEALTH] = { "Health", 50, 75 },
	[POWERUP_FRENZY] = { "Frenzy", 40, 40 },
	[POWERUP_NUKE]   = { "Nuke",   10, 10 },	/* rarest */
};

const char *powerup_name(powerup_type_t type)
{
	if ((unsigned)type >= POWERUP_COUNT)
		return "?";
	return powerup_info[type].name;
}

static int drop_weight(const game_t *g, powerup_type_t type)
{
	return g->boss.active ? powerup_info[type].boss_weight :
				powerup_info[type].weight;
}

static powerup_type_t random_powerup(game_t *g)
{
	int total = 0;
	for (int t = 0; t < POWERUP_COUNT; t++)
		total += drop_weight(g, t);

	float r = rand_range(&g->rng, 0.0f, (float)total);
	for (int t = 0; t < POWERUP_COUNT - 1; t++) {
		r -= (float)drop_weight(g, t);
		if (r < 0.0f)
			return t;
	}
	return POWERUP_COUNT - 1;
}

powerup_type_t game_pickup_type(const game_t *g, int n)
{
	return g->powerup_log[n % POWERUP_LOG_SIZE];
}

powerup_t *game_spawn_powerup(game_t *g, powerup_type_t type, vec2_t pos)
{
	if ((unsigned)type >= POWERUP_COUNT)
		return NULL;
	for (size_t i = 0; i < GAME_MAX_POWERUPS; i++) {
		powerup_t *pu = &g->powerups[i];
		if (pu->active)
			continue;
		*pu = (powerup_t){ pos, POWERUP_RADIUS, type, true };
		return pu;
	}
	return NULL;
}

static void kill_enemy(game_t *g, enemy_t *e, float blast);
static void damage_boss(game_t *g, int dmg);

static void detonate_nuke(game_t *g)
{
	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++)
		if (g->enemies[i].active)
			kill_enemy(g, &g->enemies[i], NUKE_BLAST);
	if (g->boss.active)
		damage_boss(g, scale_int(g->boss.max_health,
					 BOSS_NUKE_DAMAGE_FRAC));
	for (size_t i = 0; i < GAME_MAX_PROJECTILES; i++)
		if (g->projectiles[i].owner == OWNER_ENEMY)
			g->projectiles[i].active = false;
	g->nuke_flash_left = NUKE_FLASH_TIME;
}

void game_apply_powerup(game_t *g, powerup_type_t type)
{
	player_t *p = &g->player;
	if (!p->alive || (unsigned)type >= POWERUP_COUNT)
		return;
	g->powerup_log[g->stats.powerups_collected % POWERUP_LOG_SIZE] = type;
	g->stats.powerups_collected++;

	switch (type) {
	case POWERUP_HEALTH:
		p->health = p->max_health;
		break;
	case POWERUP_FRENZY:
		/* With unlimited ammo a pending reload is pointless. */
		if (player_is_reloading(p)) {
			p->reload_left = 0.0f;
			p->bullets = BULLET_MAG_SIZE;
			p->missiles = MISSILE_MAG_SIZE;
		}
		p->frenzy_left = FRENZY_DURATION;
		break;
	case POWERUP_NUKE:
		detonate_nuke(g);
		break;
	default:
		break;
	}
}

static void update_powerups(game_t *g, float dt)
{
	const player_t *p = &g->player;
	for (size_t i = 0; i < GAME_MAX_POWERUPS; i++) {
		powerup_t *pu = &g->powerups[i];
		if (!pu->active)
			continue;
		pu->pos.y += POWERUP_FALL_SPEED * dt;
		if (p->alive &&
		    circles_overlap(pu->pos, pu->radius, p->pos, p->radius)) {
			pu->active = false;
			game_apply_powerup(g, pu->type);
		} else if (pu->pos.y - pu->radius > g->height) {
			pu->active = false;
		}
	}
}

/* ---- player ------------------------------------------------------------ */

bool player_has_frenzy(const player_t *p)
{
	return p->frenzy_left > 0.0f;
}

float player_frenzy_left_frac(const player_t *p)
{
	return player_has_frenzy(p) ? p->frenzy_left / FRENZY_DURATION : 0.0f;
}

bool player_is_reloading(const player_t *p)
{
	return p->reload_left > 0.0f;
}

float player_reload_progress(const player_t *p)
{
	if (!player_is_reloading(p))
		return 0.0f;
	return 1.0f - p->reload_left / PLAYER_RELOAD_TIME;
}

bool player_reload(player_t *p)
{
	if (!p->alive || player_is_reloading(p) || player_has_frenzy(p) ||
	    (p->bullets >= BULLET_MAG_SIZE && p->missiles >= MISSILE_MAG_SIZE))
		return false;
	p->reload_left = PLAYER_RELOAD_TIME;
	return true;
}

bool player_fire(game_t *g, weapon_t w)
{
	player_t *p = &g->player;
	if (!p->alive || player_is_reloading(p))
		return false;

	bool frenzy = player_has_frenzy(p);
	vec2_t muzzle = { p->pos.x, p->pos.y - p->radius };
	if (w == WEAPON_MISSILE) {
		if (p->missile_cooldown_left > 0.0f ||
		    (!frenzy && p->missiles <= 0))
			return false;
		if (!spawn_projectile(g, muzzle,
				      (vec2_t){ 0.0f, -MISSILE_SPEED }, w,
				      OWNER_PLAYER))
			return false;
		if (!frenzy)
			p->missiles--;
		p->missile_cooldown_left += MISSILE_COOLDOWN;
		g->stats.missiles_fired++;
		return true;
	}

	if (p->bullet_cooldown_left > 0.0f || (!frenzy && p->bullets <= 0))
		return false;
	if (!spawn_projectile(g, muzzle, (vec2_t){ 0.0f, -BULLET_SPEED }, w,
			      OWNER_PLAYER))
		return false;
	/* += keeps the sub-frame remainder so the rate isn't frame-bound. */
	p->bullet_cooldown_left +=
		frenzy ? FRENZY_BULLET_COOLDOWN : BULLET_COOLDOWN;
	g->stats.bullets_fired++;
	if (!frenzy && --p->bullets == 0)
		player_reload(p);
	return true;
}

/* `base` is Normal-difficulty damage; the config's scale applies. */
static void damage_player(game_t *g, int base)
{
	player_t *p = &g->player;
	if (!p->alive)
		return;
	int dmg = scale_int(base, g->config.enemy_damage_scale);
	if (dmg > p->health)
		dmg = p->health;
	p->health -= dmg;
	g->stats.damage_taken += dmg;
	if (p->health <= 0) {
		p->health = 0;
		p->alive = false;
		g->status = GAME_OVER;
		spawn_explosion(g, p->pos, p->radius * 3.0f);
	}
}

static void update_player(game_t *g, const game_input_t *in, float dt)
{
	player_t *p = &g->player;
	if (!p->alive)
		return;

	if (p->bullet_cooldown_left > 0.0f)
		p->bullet_cooldown_left -= dt;
	if (p->missile_cooldown_left > 0.0f)
		p->missile_cooldown_left -= dt;
	if (p->frenzy_left > 0.0f && (p->frenzy_left -= dt) <= 0.0f)
		p->frenzy_left = 0.0f;
	if (player_is_reloading(p)) {
		p->reload_left -= dt;
		if (p->reload_left <= 0.0f) {
			p->reload_left = 0.0f;
			p->bullets = BULLET_MAG_SIZE;
			p->missiles = MISSILE_MAG_SIZE;
		}
	}

	float mx = clampf(in->move_x, -1.0f, 1.0f);
	float my = clampf(in->move_y, -1.0f, 1.0f);
	p->pos.x = clampf(p->pos.x + mx * PLAYER_SPEED * dt, p->radius,
			  g->width - p->radius);
	p->pos.y = clampf(p->pos.y + my * PLAYER_SPEED * dt, p->radius,
			  g->height - p->radius);

	if (in->reload)
		player_reload(p);
	bool missile_pressed = in->fire_missile && !p->missile_held;
	p->missile_held = in->fire_missile;
	if (player_has_frenzy(p) ? missile_pressed : in->fire_missile)
		player_fire(g, WEAPON_MISSILE);
	if (in->fire_bullet)
		player_fire(g, WEAPON_BULLET);
}

/* ---- enemies ----------------------------------------------------------- */

static void kill_enemy(game_t *g, enemy_t *e, float blast)
{
	e->active = false;
	e->health = 0;
	g->stats.enemies_killed++;
	spawn_explosion(g, e->pos, blast);
}

/* Enemies the player destroys may drop a power-up. */
static void damage_enemy(game_t *g, enemy_t *e, int dmg)
{
	e->health -= dmg;
	if (e->health > 0)
		return;
	kill_enemy(g, e, ENEMY_DEATH_BLAST);
	if (rand_range(&g->rng, 0.0f, 1.0f) < g->config.powerup_drop_chance)
		game_spawn_powerup(g, random_powerup(g), e->pos);
}

static void missile_blast(game_t *g, vec2_t at)
{
	spawn_explosion(g, at, MISSILE_BLAST_RADIUS);
	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
		enemy_t *e = &g->enemies[i];
		if (e->active && circles_overlap(at, MISSILE_BLAST_RADIUS,
						 e->pos, e->radius))
			damage_enemy(g, e, MISSILE_DAMAGE);
	}

	const boss_t *b = &g->boss;
	if (b->active &&
	    circles_overlap(at, MISSILE_BLAST_RADIUS, b->pos, b->radius))
		damage_boss(g, MISSILE_DAMAGE);
}

/* `angle` is radians from straight down, positive towards +x. */
static void fire_enemy_bullet(game_t *g, vec2_t from, float angle)
{
	vec2_t vel = { sinf(angle) * ENEMY_BULLET_SPEED,
		       cosf(angle) * ENEMY_BULLET_SPEED };

	spawn_projectile(g, from, vel, WEAPON_BULLET, OWNER_ENEMY);
}

/* Fly straight at the target; returns true on arrival. */
static bool swoop(enemy_t *e, float dt)
{
	float dx = e->target.x - e->pos.x, dy = e->target.y - e->pos.y;
	float step = ENEMY_SWOOP_SPEED * dt;
	if (dx * dx + dy * dy <= step * step) {
		e->pos = e->target;
		return true;
	}
	float inv = step / sqrtf(dx * dx + dy * dy);
	e->pos.x += dx * inv;
	e->pos.y += dy * inv;
	return false;
}

/*
 * Strafe the whole formation together, invaders-style: when any member
 * reaches a side edge, everyone reverses.
 */
static void move_formation(game_t *g, float dt)
{
	float dx = g->formation_dir * ENEMY_STRAFE_SPEED * dt;
	float overshoot = 0.0f;

	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
		enemy_t *e = &g->enemies[i];
		if (!e->active || e->state != ENEMY_IN_FORMATION)
			continue;
		e->pos.x += dx;
		e->pos.y = fminf(e->pos.y + ENEMY_ADVANCE_SPEED * dt,
				 g->enemy_floor_y);

		float past;
		if (g->formation_dir > 0.0f)
			past = e->pos.x + e->radius - g->width;
		else
			past = e->radius - e->pos.x;
		if (past > overshoot)
			overshoot = past;
	}

	if (overshoot > 0.0f) {
		for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
			enemy_t *e = &g->enemies[i];
			if (e->active && e->state == ENEMY_IN_FORMATION)
				e->pos.x -= g->formation_dir * overshoot;
		}
		g->formation_dir = -g->formation_dir;
	}
}

static void update_enemies(game_t *g, float dt)
{
	player_t *p = &g->player;

	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
		enemy_t *e = &g->enemies[i];
		if (e->active && e->state == ENEMY_SWOOPING && swoop(e, dt))
			e->state = ENEMY_IN_FORMATION;
	}
	move_formation(g, dt);

	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
		enemy_t *e = &g->enemies[i];
		if (!e->active)
			continue;

		if (p->alive &&
		    circles_overlap(e->pos, e->radius, p->pos, p->radius)) {
			damage_player(g, ENEMY_RAM_DAMAGE);
			damage_enemy(g, e, e->health);
			continue;
		}

		if (e->state != ENEMY_IN_FORMATION)
			continue;
		e->fire_left -= dt;
		if (e->fire_left <= 0.0f) {
			e->fire_left = enemy_fire_delay(g);
			vec2_t muzzle = { e->pos.x, e->pos.y + e->radius };
			fire_enemy_bullet(g, muzzle, 0.0f);
		}
	}
}

/* ---- boss -------------------------------------------------------------- */

boss_t *game_spawn_boss(game_t *g)
{
	boss_t *b = &g->boss;
	float scale = g->config.enemy_health_scale;

	if (b->active)
		return NULL;
	*b = (boss_t){
		.pos = { g->width * 0.5f, -BOSS_RADIUS },
		.radius = BOSS_RADIUS,
		.state = BOSS_ENTERING,
		.fire_left = BOSS_FIRE_INTERVAL,
		.active = true,
	};
	b->max_health = max_int(scale_int(BOSS_MAX_HEALTH, scale), 1);
	b->health = b->max_health;
	return b;
}

float boss_health_frac(const boss_t *b)
{
	if (!b->active)
		return 0.0f;
	return (float)b->health / (float)b->max_health;
}

/* The Black Halo breaks apart: a ring of blasts around a big central one. */
static void destroy_boss(game_t *g)
{
	boss_t *b = &g->boss;

	b->active = false;
	b->health = 0;
	g->stats.enemies_killed++;
	spawn_explosion(g, b->pos, b->radius * 2.0f);

	/* Escorts go down with it, so the win isn't left waiting on them. */
	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++)
		if (g->enemies[i].active)
			kill_enemy(g, &g->enemies[i], ENEMY_DEATH_BLAST);

	for (int i = 0; i < BOSS_DEATH_BLASTS; i++) {
		float a = 6.2831853f * (float)i / BOSS_DEATH_BLASTS;
		vec2_t at = { b->pos.x + cosf(a) * b->radius,
			      b->pos.y + sinf(a) * b->radius };

		spawn_explosion(g, at, b->radius);
	}
}

static void damage_boss(game_t *g, int dmg)
{
	boss_t *b = &g->boss;

	b->health -= dmg;
	if (b->health <= 0)
		destroy_boss(g);
	else if (b->health < b->max_health * BOSS_ENRAGE_FRAC)
		b->enraged = true;
}

/* Fan of bullets spread evenly around straight down. */
static void boss_fan_attack(game_t *g, vec2_t muzzle)
{
	float step = 2.0f * BOSS_SPREAD_ANGLE / (BOSS_SPREAD_SHOTS - 1);

	for (int i = 0; i < BOSS_SPREAD_SHOTS; i++)
		fire_enemy_bullet(g, muzzle, -BOSS_SPREAD_ANGLE + step * i);
}

/* Tight group of bullets aimed at the player. */
static void boss_aimed_attack(game_t *g, vec2_t muzzle)
{
	const player_t *p = &g->player;
	float aim = atan2f(p->pos.x - muzzle.x, p->pos.y - muzzle.y);
	float first = aim - BOSS_BURST_ANGLE * (BOSS_BURST_SHOTS - 1) * 0.5f;

	for (int i = 0; i < BOSS_BURST_SHOTS; i++)
		fire_enemy_bullet(g, muzzle, first + BOSS_BURST_ANGLE * i);
}

/* Escorts fly in below the boss, and again whenever they're wiped out. */
static void update_escorts(game_t *g, float dt)
{
	boss_t *b = &g->boss;
	int cols = g->config.boss_escort_cols;
	int rows = g->config.boss_escort_rows;
	float top = g->height * BOSS_HOLD_FRAC + BOSS_RADIUS + 2 * ENEMY_RADIUS;

	if (cols <= 0 || rows <= 0 || count_enemies(g) > 0)
		return;
	b->escort_left -= dt;
	if (b->escort_left > 0.0f)
		return;
	spawn_formation(g, cols, rows, top);
	b->escort_left = BOSS_ESCORT_DELAY;
}

static void update_boss(game_t *g, float dt)
{
	boss_t *b = &g->boss;
	player_t *p = &g->player;
	float speedup = b->enraged ? BOSS_ENRAGE_SPEEDUP : 1.0f;

	if (!b->active)
		return;

	if (b->ram_cooldown_left > 0.0f)
		b->ram_cooldown_left -= dt;
	if (p->alive && b->ram_cooldown_left <= 0.0f &&
	    circles_overlap(b->pos, b->radius, p->pos, p->radius)) {
		damage_player(g, ENEMY_RAM_DAMAGE);
		b->ram_cooldown_left = BOSS_RAM_COOLDOWN;
	}

	update_escorts(g, dt);

	if (b->state == BOSS_ENTERING) {
		float hold_y = g->height * BOSS_HOLD_FRAC;

		b->pos.y += BOSS_ENTER_SPEED * dt;
		if (b->pos.y >= hold_y) {
			b->pos.y = hold_y;
			b->state = BOSS_FIGHTING;
		}
		return;
	}

	/* Sweep across the full width, starting from the center. */
	float reach = g->width * 0.5f - b->radius;

	b->sweep += BOSS_STRAFE_RATE * speedup * dt;
	b->pos.x = g->width * 0.5f + reach * sinf(b->sweep);

	b->fire_left -= dt * speedup * g->config.enemy_fire_rate_scale;
	if (b->fire_left > 0.0f)
		return;
	b->fire_left += BOSS_FIRE_INTERVAL;

	vec2_t muzzle = { b->pos.x, b->pos.y + b->radius };

	if (b->attacks % 2 == 0)
		boss_fan_attack(g, muzzle);
	else
		boss_aimed_attack(g, muzzle);
	b->attacks++;
}

/* ---- projectiles & explosions ------------------------------------------ */

/* Returns true if the projectile hit something and was consumed. */
static bool resolve_hit(game_t *g, projectile_t *pr)
{
	if (pr->owner == OWNER_ENEMY) {
		player_t *p = &g->player;
		if (!p->alive ||
		    !circles_overlap(pr->pos, pr->radius, p->pos, p->radius))
			return false;
		damage_player(g, ENEMY_BULLET_DAMAGE);
		return true;
	}

	for (size_t i = 0; i < GAME_MAX_ENEMIES; i++) {
		enemy_t *e = &g->enemies[i];
		if (!e->active ||
		    !circles_overlap(pr->pos, pr->radius, e->pos, e->radius))
			continue;
		if (pr->type == WEAPON_MISSILE) {
			missile_blast(g, pr->pos);
		} else {
			g->stats.bullets_hit++;
			damage_enemy(g, e, BULLET_DAMAGE);
		}
		return true;
	}

	const boss_t *b = &g->boss;
	if (!b->active ||
	    !circles_overlap(pr->pos, pr->radius, b->pos, b->radius))
		return false;
	if (pr->type == WEAPON_MISSILE) {
		missile_blast(g, pr->pos);
	} else {
		g->stats.bullets_hit++;
		damage_boss(g, BULLET_DAMAGE);
	}
	return true;
}

static void update_projectiles(game_t *g, float dt)
{
	for (size_t i = 0; i < GAME_MAX_PROJECTILES; i++) {
		projectile_t *pr = &g->projectiles[i];
		if (!pr->active)
			continue;
		pr->pos.x += pr->vel.x * dt;
		pr->pos.y += pr->vel.y * dt;
		if (out_of_bounds(g, pr->pos, pr->radius) || resolve_hit(g, pr))
			pr->active = false;
	}
}

static void update_explosions(game_t *g, float dt)
{
	for (size_t i = 0; i < GAME_MAX_EXPLOSIONS; i++) {
		explosion_t *e = &g->explosions[i];
		if (e->active && (e->time_left -= dt) <= 0.0f)
			e->active = false;
	}
}

void game_update(game_t *g, const game_input_t *in, float dt)
{
	if (dt <= 0.0f)
		return;
	g->time += dt;

	/* Explosions keep fading after game over so the last blast finishes. */
	update_explosions(g, dt);
	if (g->nuke_flash_left > 0.0f && (g->nuke_flash_left -= dt) < 0.0f)
		g->nuke_flash_left = 0.0f;
	if (g->status != GAME_PLAYING)
		return;
	g->stats.time_survived += dt;

	update_player(g, in, dt);
	update_enemies(g, dt);
	update_boss(g, dt);
	update_projectiles(g, dt);
	update_powerups(g, dt);
	if (g->status == GAME_PLAYING)
		update_waves(g, dt);
}
