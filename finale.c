#include "finale.h"

#include <math.h>
#include <string.h>

#include "story.h"
#include "ui_text.h"
#include "wolfram_backend.h"

/* Stage lengths, seconds. Stages without one end on an event. */
#define DEPART_TIME	2.2f
#define FADE_OUT_TIME	1.2f
#define BLACK_TIME	2.4f
#define FADE_IN_TIME	1.5f
#define DOOR_OPENS_AT	3.0f	/* into FINALE_ARRIVE */
#define LILY_RUNS_AT	4.2f
#define HUG_TIME	2.0f
#define GROUP_HUG_TIME	1.6f
#define LINGER_TIME	2.5f
#define FADE_FINAL_TIME	2.5f

#define TALK_CHARS_PER_SEC	28.0f	/* slower than in flight */
#define SHOUT_TIME		2.2f	/* Lily's shout stays up this long */
#define SHOUT_CHARS_PER_SEC	40.0f

/* Key places in the scene, texels. */
#define PATH_X		120.0f
#define MEET_Y		116.0f	/* where Mercer waits if Lily is slow */
#define PORCH_Y		82.0f	/* where the family meets */
#define DOOR_Y		60.0f

static const char SHOUT[] = "DADDY!!!";

static const struct {
	speaker_t who;
	const char *text;
} CLOSING_LINES[] = {
	{ SPEAKER_ANNA, "(tearfully) You made it back to me" },
	{ SPEAKER_MERCER, "It's good to be home..." },
};

#define CLOSING_COUNT	((int)(sizeof(CLOSING_LINES) / sizeof(CLOSING_LINES[0])))

/* ---- sprites ----------------------------------------------------------- */

/*
 * Characters in a slightly tilted top-down view: front when facing the
 * camera, back (just hair) when facing the house. '.' is transparent.
 */
typedef struct {
	const char *const *front;
	const char *const *back;
	int w, h;
} sprite_t;

static const char *const MERCER_FRONT[] = {
	"..hhhh..",
	".hhhhhh.",
	".hseesh.",
	".hssssh.",
	"..ssss..",
	".oooooo.",
	"ooOooooo",
	"soooooOs",
	".oooooo.",
	".gg..gg.",
	".gg..gg.",
	".kk..kk.",
};

static const char *const MERCER_BACK[] = {
	"..hhhh..",
	".hhhhhh.",
	".hhhhhh.",
	".hhhhhh.",
	"..ssss..",
	".oooooo.",
	"ooooOooo",
	"soooooos",
	".oOoooo.",
	".gg..gg.",
	".gg..gg.",
	".kk..kk.",
};

static const char *const ANNA_FRONT[] = {
	"..aaaa..",
	".aaaaaa.",
	".aseesa.",
	".assssa.",
	".aassaa.",
	".yyyyyy.",
	"syyyyyys",
	".yyyyyy.",
	".yyyyyy.",
	"yyyyyyyy",
	"..s..s..",
	"..k..k..",
};

static const char *const ANNA_BACK[] = {
	"..aaaa..",
	".aaaaaa.",
	".aaaaaa.",
	".aaaaaa.",
	".aaaaaa.",
	".yyyyyy.",
	"syyyyyys",
	".yyyyyy.",
	".yyyyyy.",
	"yyyyyyyy",
	"..s..s..",
	"..k..k..",
};

static const char *const LILY_FRONT[] = {
	"r.aa.r",
	"aaaaaa",
	"asesea",
	".ssss.",
	".bbbb.",
	"sbbbbs",
	".bbbb.",
	".s..s.",
	".k..k.",
};

static const char *const LILY_BACK[] = {
	"r.aa.r",
	"aaaaaa",
	"aaaaaa",
	".aaaa.",
	".bbbb.",
	"sbbbbs",
	".bbbb.",
	".s..s.",
	".k..k.",
};

static const char *const SON_FRONT[] = {
	".dddd.",
	"dddddd",
	"dsesed",
	".ssss.",
	"srrrrs",
	".rrrr.",
	".nnnn.",
	".k..k.",
};

static const char *const SON_BACK[] = {
	".dddd.",
	"dddddd",
	"dddddd",
	".dddd.",
	"srrrrs",
	".rrrr.",
	".nnnn.",
	".k..k.",
};

static const char *const HEART[] = {
	".r.r.",
	"rrrrr",
	".rrr.",
	"..r..",
};

static const sprite_t SPRITES[ACTOR_COUNT] = {
	[ACTOR_MERCER] = { MERCER_FRONT, MERCER_BACK, 8, 12 },
	[ACTOR_ANNA] = { ANNA_FRONT, ANNA_BACK, 8, 12 },
	[ACTOR_LILY] = { LILY_FRONT, LILY_BACK, 6, 9 },
	[ACTOR_SON] = { SON_FRONT, SON_BACK, 6, 8 },
};

static SDL_Color sprite_color(char ch)
{
	switch (ch) {
	case 'h': return (SDL_Color){ 92, 64, 41, 255 };	/* Mercer's hair */
	case 'o': return (SDL_Color){ 84, 97, 71, 255 };	/* flight jacket */
	case 'O': return (SDL_Color){ 56, 64, 46, 255 };	/* torn patch */
	case 'g': return (SDL_Color){ 70, 74, 66, 255 };	/* trousers */
	case 'a': return (SDL_Color){ 115, 64, 31, 255 };	/* Anna/Lily hair */
	case 'y': return (SDL_Color){ 242, 204, 89, 255 };	/* sundress */
	case 'b': return (SDL_Color){ 140, 191, 242, 255 };	/* Lily's shirt */
	case 'd': return (SDL_Color){ 51, 36, 24, 255 };	/* boy's hair */
	case 'r': return (SDL_Color){ 220, 60, 80, 255 };	/* ribbons, shirt, hearts */
	case 'n': return (SDL_Color){ 60, 80, 130, 255 };	/* shorts */
	case 's': return (SDL_Color){ 236, 188, 150, 255 };	/* skin */
	case 'e': return (SDL_Color){ 30, 30, 40, 255 };	/* eyes */
	case 'k': return (SDL_Color){ 40, 32, 28, 255 };	/* shoes */
	default:  return (SDL_Color){ 255, 0, 255, 255 };
	}
}

/*
 * Draw a sprite with its bottom center at (x, y). `step` 1 or 2 lifts one
 * foot for walking; 0 stands still.
 */
static void draw_sprite(SDL_Renderer *r, const char *const *rows, int w, int h,
			float x, float y, int step)
{
	int x0 = (int)SDL_floorf(x - w / 2.0f);
	int y0 = (int)SDL_floorf(y) - h;

	for (int row = 0; row < h; row++) {
		for (int col = 0; col < w; col++) {
			char ch = rows[row][col];
			bool lifted = row == h - 1 &&
				      ((step == 1 && col < w / 2) ||
				       (step == 2 && col >= w / 2));

			if (ch == '.' || lifted)
				continue;
			SDL_Color c = sprite_color(ch);
			SDL_FRect px = { (float)(x0 + col), (float)(y0 + row), 1, 1 };

			SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 255);
			SDL_RenderFillRect(r, &px);
		}
	}
}

/* ---- the backdrop ------------------------------------------------------ */

static Uint32 pixels[SCENE_W * SCENE_H];

static Uint32 argb(int r, int g, int b)
{
	return 0xFF000000u | (Uint32)r << 16 | (Uint32)g << 8 | (Uint32)b;
}

static void put(int x, int y, Uint32 c)
{
	if (x >= 0 && x < SCENE_W && y >= 0 && y < SCENE_H)
		pixels[y * SCENE_W + x] = c;
}

static void fill(int x0, int y0, int x1, int y1, Uint32 c)
{
	for (int y = y0; y < y1; y++)
		for (int x = x0; x < x1; x++)
			put(x, y, c);
}

static void disc(int cx, int cy, int radius, Uint32 c)
{
	for (int y = -radius; y <= radius; y++)
		for (int x = -radius; x <= radius; x++)
			if (x * x + y * y <= radius * radius)
				put(cx + x, cy + y, c);
}

/* Cheap per-texel noise for gravel and shingles. */
static unsigned hash(int x, int y)
{
	unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u;

	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

/* Grass textured with Rule 30, like the world the war was fought over. */
static void paint_grass(void)
{
	uint8_t row[SCENE_W], next[SCENE_W];

	wolfram_init_row(row, SCENE_W, WOLFRAM_INIT_RANDOM, 1234);
	for (int y = 0; y < SCENE_H; y++) {
		for (int x = 0; x < SCENE_W; x++) {
			int light = row[x] ? 12 : 0;

			put(x, y, argb(66 + light, 112 + light, 52 + light / 2));
		}
		rule30(row, next, SCENE_W, WOLFRAM_EDGE_WRAP);
		memcpy(row, next, sizeof(row));
	}
}

static void paint_tree(int cx, int cy, int radius)
{
	disc(cx + 4, cy + 5, radius, argb(46, 82, 38));		/* shadow */
	disc(cx, cy, radius, argb(42, 80, 38));
	disc(cx - radius / 3, cy - radius / 3, radius / 2, argb(62, 108, 52));
}

static void paint_house(void)
{
	/* Gabled roof, ridge running left to right; the top slope catches
	 * the last of the sun. */
	fill(82, 12, 158, 34, argb(160, 80, 58));
	fill(82, 34, 158, 54, argb(120, 56, 44));
	for (int y = 14; y < 54; y += 4)
		fill(82, y, 158, y + 1, argb(100, 46, 36));
	for (int y = 12; y < 54; y++)
		for (int x = 82; x < 158; x++)
			if (hash(x, y) % 9 == 0)
				put(x, y, argb(135, 66, 50));
	fill(82, 33, 158, 35, argb(90, 42, 32));	/* ridge */
	fill(138, 16, 146, 24, argb(110, 104, 98));	/* chimney */
	fill(140, 18, 144, 22, argb(40, 36, 34));

	/* Front wall, windows lit from inside, and the door. */
	fill(82, 54, 158, 60, argb(206, 196, 176));
	fill(94, 55, 104, 58, argb(255, 214, 130));
	fill(136, 55, 146, 58, argb(255, 214, 130));
	fill(115, 54, 125, 60, argb(96, 60, 38));

	/* Porch boards, steps, and the porch light. */
	fill(100, 60, 140, 72, argb(150, 110, 70));
	for (int y = 62; y < 72; y += 3)
		fill(100, y, 140, y + 1, argb(126, 92, 58));
	fill(112, 72, 128, 76, argb(176, 166, 152));
	put(136, 58, argb(255, 244, 190));

	/* Flower beds along the wall. */
	for (int x = 84; x < 98; x++)
		for (int y = 60; y < 64; y++)
			put(x, y, hash(x, y) % 3 ? argb(90, 64, 44) :
			    argb(230, 90 + (int)(hash(y, x) % 120), 110));
	for (int x = 142; x < 156; x++)
		for (int y = 60; y < 64; y++)
			put(x, y, hash(x, y) % 3 ? argb(90, 64, 44) :
			    argb(230, 90 + (int)(hash(y, x) % 120), 110));
}

static void paint_path_and_fence(void)
{
	for (int y = 76; y < SCENE_H; y++) {
		for (int x = 114; x < 127; x++) {
			int n = (int)(hash(x, y) % 24);

			put(x, y, argb(148 + n, 138 + n, 118 + n));
		}
	}

	/* Picket fence across the yard, open where the path goes through. */
	for (int x = 50; x < 190; x++) {
		if (x >= 110 && x < 131)
			continue;
		put(x, 101, argb(196, 190, 178));
		if (x % 4 == 0) {
			put(x, 99, argb(222, 216, 204));
			put(x, 100, argb(222, 216, 204));
			put(x, 102, argb(150, 144, 134));
		}
	}
}

static void paint_backdrop(void)
{
	paint_grass();
	paint_path_and_fence();
	paint_tree(40, 40, 14);
	paint_tree(204, 30, 12);
	paint_tree(24, 128, 11);
	paint_tree(214, 122, 13);
	paint_tree(176, 146, 7);
	paint_house();
}

/* ---- setup ------------------------------------------------------------- */

bool finale_init(finale_t *f, SDL_Renderer *r)
{
	memset(f, 0, sizeof(*f));
	f->renderer = r;
	f->stage = FINALE_DONE;

	paint_backdrop();
	f->ground = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888,
				      SDL_TEXTUREACCESS_STATIC,
				      SCENE_W, SCENE_H);
	f->canvas = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888,
				      SDL_TEXTUREACCESS_TARGET,
				      SCENE_W, SCENE_H);
	if (!f->ground || !f->canvas)
		return false;
	SDL_UpdateTexture(f->ground, NULL, pixels, SCENE_W * sizeof(Uint32));
	SDL_SetTextureScaleMode(f->canvas, SDL_SCALEMODE_NEAREST);
	return true;
}

void finale_quit(finale_t *f)
{
	if (f->ground)
		SDL_DestroyTexture(f->ground);
	if (f->canvas)
		SDL_DestroyTexture(f->canvas);
	f->ground = NULL;
	f->canvas = NULL;
}

void finale_start(finale_t *f)
{
	memset(f->actors, 0, sizeof(f->actors));
	memset(f->hearts, 0, sizeof(f->hearts));
	f->stage = FINALE_DEPART;
	f->t = 0.0f;
	f->time = 0.0f;
	f->door_open = false;
	f->shout_time = -1.0f;
	f->line = 0;
	f->shown = 0.0f;
	f->line_time = 0.0f;
}

/* ---- update ------------------------------------------------------------ */

static void set_stage(finale_t *f, finale_stage_t stage)
{
	f->stage = stage;
	f->t = 0.0f;
}

static void walk_to(actor_t *a, float x, float y, float speed)
{
	a->target = (vec2_t){ x, y };
	a->speed = speed;
}

static bool at_target(const actor_t *a)
{
	return fabsf(a->pos.x - a->target.x) < 0.5f &&
	       fabsf(a->pos.y - a->target.y) < 0.5f;
}

static void move_actor(actor_t *a, float dt)
{
	float dx = a->target.x - a->pos.x, dy = a->target.y - a->pos.y;
	float dist = sqrtf(dx * dx + dy * dy), step = a->speed * dt;

	if (dist <= step) {
		a->pos = a->target;
		return;
	}
	a->pos.x += dx / dist * step;
	a->pos.y += dy / dist * step;
}

/* Hearts float up from the hug at a gentle rate. */
static void update_hearts(finale_t *f, float dt, bool spawning, vec2_t at)
{
	if (spawning && (f->heart_timer -= dt) <= 0.0f) {
		for (int i = 0; i < FINALE_HEARTS; i++) {
			heart_t *h = &f->hearts[i];

			if (h->active)
				continue;
			h->pos = (vec2_t){ at.x + SDL_randf() * 16.0f - 8.0f,
					   at.y - 14.0f };
			h->life = 1.6f;
			h->active = true;
			break;
		}
		f->heart_timer = 0.3f;
	}

	for (int i = 0; i < FINALE_HEARTS; i++) {
		heart_t *h = &f->hearts[i];

		if (!h->active)
			continue;
		h->pos.y -= 7.0f * dt;
		if ((h->life -= dt) <= 0.0f)
			h->active = false;
	}
}

/* The jet's last seconds on the game screen. */
static void update_departure(finale_t *f, render_game_t *rg, float dt)
{
	game_input_t none = { 0 };
	player_t *p = &rg->game.player;

	if (f->stage == FINALE_DEPART) {
		rg_set_afterburner(rg, 1.0f);
		p->pos.y -= (25.0f + 170.0f * f->t) * dt;	/* accelerating */
		if (f->t >= DEPART_TIME)
			set_stage(f, FINALE_FADE_OUT);
	} else if (f->t >= FADE_OUT_TIME) {
		rg_set_afterburner(rg, -1.0f);
		set_stage(f, FINALE_BLACK);
	}
	rg_update(rg, &none, dt);
}

static void family_steps_out(finale_t *f)
{
	actor_t *anna = &f->actors[ACTOR_ANNA];
	actor_t *lily = &f->actors[ACTOR_LILY];
	actor_t *son = &f->actors[ACTOR_SON];

	f->door_open = true;
	anna->pos = son->pos = lily->pos = (vec2_t){ PATH_X, DOOR_Y + 4 };
	anna->visible = lily->visible = son->visible = true;
	walk_to(anna, PATH_X - 8, 68, 10);
	walk_to(son, PATH_X + 8, 69, 10);
	walk_to(lily, PATH_X, 72, 10);
}

void finale_update(finale_t *f, render_game_t *rg, float dt)
{
	actor_t *mercer = &f->actors[ACTOR_MERCER];
	actor_t *anna = &f->actors[ACTOR_ANNA];
	actor_t *lily = &f->actors[ACTOR_LILY];
	actor_t *son = &f->actors[ACTOR_SON];

	if (f->stage == FINALE_DONE)
		return;
	f->t += dt;
	f->time += dt;

	switch (f->stage) {
	case FINALE_DEPART:
	case FINALE_FADE_OUT:
		update_departure(f, rg, dt);
		return;
	case FINALE_BLACK:
		if (f->t >= BLACK_TIME) {
			set_stage(f, FINALE_ARRIVE);
			mercer->pos = (vec2_t){ PATH_X, SCENE_H + 14 };
			mercer->visible = true;
			mercer->facing_up = true;
			walk_to(mercer, PATH_X, MEET_Y, 14);
		}
		return;
	case FINALE_ARRIVE:
		if (!f->door_open && f->t >= DOOR_OPENS_AT)
			family_steps_out(f);
		if (f->t >= LILY_RUNS_AT) {
			if (f->shout_time < 0.0f)
				f->shout_time = 0.0f;
			/*
			 * She runs into his arms: standing just past him, so
			 * her face shows over his shoulder.
			 */
			walk_to(lily, mercer->pos.x + 1, mercer->pos.y - 6, 42);
			if (at_target(lily)) {
				walk_to(mercer, mercer->pos.x, mercer->pos.y, 0);
				set_stage(f, FINALE_DAUGHTER_HUG);
			}
		}
		break;
	case FINALE_DAUGHTER_HUG:
		if (f->t >= HUG_TIME) {
			/* Hand in hand up the path to the others. */
			lily->facing_up = true;
			walk_to(mercer, PATH_X, PORCH_Y + 8, 10);
			walk_to(anna, PATH_X - 6, PORCH_Y - 4, 6);
			walk_to(son, PATH_X + 6, PORCH_Y - 3, 6);
			set_stage(f, FINALE_WALK_TOGETHER);
		}
		break;
	case FINALE_WALK_TOGETHER:
		walk_to(lily, mercer->pos.x + 7, mercer->pos.y, 16);
		if (at_target(mercer)) {
			/* Everyone folds in around him, facing him. */
			lily->facing_up = false;
			walk_to(anna, mercer->pos.x, mercer->pos.y - 5, 8);
			walk_to(son, mercer->pos.x - 6, mercer->pos.y - 3, 8);
			walk_to(lily, mercer->pos.x + 6, mercer->pos.y - 2, 8);
			set_stage(f, FINALE_GROUP_HUG);
		}
		break;
	case FINALE_GROUP_HUG:
		if (f->t >= GROUP_HUG_TIME)
			set_stage(f, FINALE_TALK);
		break;
	case FINALE_TALK:
		f->shown += TALK_CHARS_PER_SEC * dt;
		f->line_time += dt;
		break;
	case FINALE_LINGER:
		if (f->t >= LINGER_TIME)
			set_stage(f, FINALE_FADE_FINAL);
		break;
	case FINALE_FADE_FINAL:
		if (f->t >= FADE_FINAL_TIME)
			set_stage(f, FINALE_DONE);
		break;
	default:
		break;
	}

	if (f->shout_time >= 0.0f)
		f->shout_time += dt;
	for (int i = 0; i < ACTOR_COUNT; i++)
		move_actor(&f->actors[i], dt);

	bool hugging = f->stage == FINALE_DAUGHTER_HUG ||
		       f->stage >= FINALE_GROUP_HUG;
	update_hearts(f, dt, hugging && f->stage < FINALE_FADE_FINAL,
		      mercer->pos);
}

void finale_advance(finale_t *f)
{
	if (f->stage != FINALE_TALK)
		return;

	float len = (float)strlen(CLOSING_LINES[f->line].text);

	if (f->shown < len) {
		f->shown = len;
		return;
	}
	f->shown = 0.0f;
	f->line_time = 0.0f;
	if (++f->line >= CLOSING_COUNT)
		set_stage(f, FINALE_LINGER);
}

bool finale_done(const finale_t *f)
{
	return f->stage == FINALE_DONE;
}

/* ---- drawing ----------------------------------------------------------- */

/* Largest 3:2 rect that fits the window, centered. */
static SDL_FRect scene_view(SDL_Renderer *r)
{
	int w = 0, h = 0;
	SDL_FRect v;

	SDL_GetCurrentRenderOutputSize(r, &w, &h);
	float scale = SDL_min((float)w / SCENE_W, (float)h / SCENE_H);

	v.w = SCENE_W * scale;
	v.h = SCENE_H * scale;
	v.x = SDL_floorf((w - v.w) / 2);
	v.y = SDL_floorf((h - v.h) / 2);
	return v;
}

static void draw_black(SDL_Renderer *r, float alpha)
{
	if (alpha <= 0.0f)
		return;
	SDL_SetRenderDrawColor(r, 0, 0, 0, (Uint8)(255 * SDL_min(alpha, 1.0f)));
	SDL_RenderFillRect(r, NULL);
}

static int walk_step(const finale_t *f, const actor_t *a)
{
	if (at_target(a) || a->speed <= 0.0f)
		return 0;
	return 1 + (int)(f->time * 7.0f) % 2;
}

/* Everyone, back to front, plus hearts and Anna's tear, into the canvas. */
static void draw_scene(finale_t *f)
{
	SDL_Renderer *r = f->renderer;
	int order[ACTOR_COUNT] = { ACTOR_MERCER, ACTOR_ANNA, ACTOR_LILY, ACTOR_SON };

	SDL_SetRenderTarget(r, f->canvas);
	SDL_RenderTexture(r, f->ground, NULL, NULL);

	if (f->door_open) {
		SDL_FRect door = { 115, 54, 10, 6 };
		SDL_FRect spill = { 112, 60, 16, 10 };

		SDL_SetRenderDrawColor(r, 255, 210, 130, 255);
		SDL_RenderFillRect(r, &door);
		SDL_SetRenderDrawColor(r, 255, 210, 130, 70);
		SDL_RenderFillRect(r, &spill);
	}

	/* Painter's order: whoever stands nearer the bottom is in front. */
	for (int i = 1; i < ACTOR_COUNT; i++)
		for (int j = i; j > 0 &&
		     f->actors[order[j]].pos.y < f->actors[order[j - 1]].pos.y; j--) {
			int tmp = order[j];

			order[j] = order[j - 1];
			order[j - 1] = tmp;
		}
	for (int i = 0; i < ACTOR_COUNT; i++) {
		const actor_t *a = &f->actors[order[i]];
		const sprite_t *s = &SPRITES[order[i]];

		if (!a->visible)
			continue;
		draw_sprite(r, a->facing_up ? s->back : s->front, s->w, s->h,
			    a->pos.x, a->pos.y, walk_step(f, a));
	}

	/* Lily's arms around him while they hug. */
	if (f->stage == FINALE_DAUGHTER_HUG) {
		const actor_t *m = &f->actors[ACTOR_MERCER];
		SDL_FRect left = { SDL_floorf(m->pos.x) - 5, SDL_floorf(m->pos.y) - 6, 1, 2 };
		SDL_FRect right = { SDL_floorf(m->pos.x) + 4, SDL_floorf(m->pos.y) - 6, 1, 2 };

		SDL_SetRenderDrawColor(r, 236, 188, 150, 255);
		SDL_RenderFillRect(r, &left);
		SDL_RenderFillRect(r, &right);
	}

	/* Happy tears while she speaks. */
	if (f->stage == FINALE_TALK && f->line == 0) {
		const actor_t *anna = &f->actors[ACTOR_ANNA];
		float drop = SDL_fmodf(f->line_time * 3.0f, 3.0f);
		SDL_FRect tear = { SDL_floorf(anna->pos.x) + 1,
				   SDL_floorf(anna->pos.y) - 9 + SDL_floorf(drop),
				   1, 1 };

		SDL_SetRenderDrawColor(r, 160, 210, 255, 255);
		SDL_RenderFillRect(r, &tear);
	}

	for (int i = 0; i < FINALE_HEARTS; i++) {
		const heart_t *h = &f->hearts[i];

		if (h->active)
			draw_sprite(r, HEART, 5, 4, h->pos.x, h->pos.y, 0);
	}

	SDL_SetRenderTarget(r, NULL);
}

/* Warm dusk light over the canvas and a glow around the porch lamp. */
static void draw_dusk(SDL_Renderer *r, SDL_FRect view, float time)
{
	float k = view.w / SCENE_W;
	float flicker = 0.9f + 0.1f * SDL_sinf(time * 3.0f);
	SDL_FColor warm = { 1.0f, 0.75f, 0.4f, 0.55f * flicker };
	SDL_FColor clear = { 1.0f, 0.75f, 0.4f, 0.0f };
	SDL_FPoint lamp = { view.x + 136.5f * k, view.y + 58.5f * k };
	SDL_Vertex v[32 * 3];

	SDL_SetRenderDrawColor(r, 255, 140, 70, 34);
	SDL_RenderFillRect(r, &view);

	for (int i = 0; i < 32; i++) {
		float a0 = 6.2831853f * i / 32, a1 = 6.2831853f * (i + 1) / 32;
		float rad = 26.0f * k;

		v[i * 3 + 0] = (SDL_Vertex){ lamp, warm, { 0, 0 } };
		v[i * 3 + 1] = (SDL_Vertex){ { lamp.x + SDL_cosf(a0) * rad,
					       lamp.y + SDL_sinf(a0) * rad },
					     clear, { 0, 0 } };
		v[i * 3 + 2] = (SDL_Vertex){ { lamp.x + SDL_cosf(a1) * rad,
					       lamp.y + SDL_sinf(a1) * rad },
					     clear, { 0, 0 } };
	}
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD);
	SDL_RenderGeometry(r, NULL, v, 32 * 3, NULL, 0);
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
}

static void draw_caption(SDL_Renderer *r, const char *text, float alpha)
{
	int w = 0, h = 0;

	SDL_GetCurrentRenderOutputSize(r, &w, &h);
	ui_text_draw(UI_FONT_DEDICATION, w / 2.0f,
		     h / 2.0f - ui_text_height(UI_FONT_DEDICATION) / 2,
		     UI_ALIGN_CENTER,
		     (SDL_Color){ 255, 255, 255, (Uint8)(255 * alpha) }, text);
}

void finale_draw(finale_t *f, render_game_t *rg)
{
	SDL_Renderer *r = f->renderer;

	switch (f->stage) {
	case FINALE_DEPART:
		rg_draw(rg, false);
		return;
	case FINALE_FADE_OUT:
		rg_draw(rg, false);
		draw_black(r, f->t / FADE_OUT_TIME);
		return;
	case FINALE_BLACK: {
		float a = SDL_min(f->t / 0.8f, (BLACK_TIME - f->t) / 0.8f);

		SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
		SDL_RenderClear(r);
		draw_caption(r, "Days later.", SDL_max(0.0f, SDL_min(a, 1.0f)));
		return;
	}
	case FINALE_DONE:
		SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
		SDL_RenderClear(r);
		return;
	default:
		break;
	}

	SDL_FRect view = scene_view(r);

	draw_scene(f);
	SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
	SDL_RenderClear(r);
	SDL_RenderTexture(r, f->canvas, NULL, &view);
	draw_dusk(r, view, f->time);

	/* Lily's shout: no waiting for a key, it fades on its own. */
	if (f->shout_time >= 0.0f && f->shout_time < SHOUT_TIME) {
		float a = SDL_min(f->shout_time / 0.15f,
				  (SHOUT_TIME - f->shout_time) / 0.4f);

		story_draw_line(r, view, SPEAKER_LILY, SHOUT,
				f->shout_time * SHOUT_CHARS_PER_SEC,
				SDL_min(a, 1.0f), f->time, false);
	}

	if (f->stage == FINALE_TALK)
		story_draw_line(r, view, CLOSING_LINES[f->line].who,
				CLOSING_LINES[f->line].text, f->shown, 1.0f,
				f->line_time, true);

	if (f->stage == FINALE_ARRIVE)
		draw_black(r, 1.0f - f->t / FADE_IN_TIME);
	else if (f->stage == FINALE_FADE_FINAL)
		draw_black(r, f->t / FADE_FINAL_TIME);
}
