#ifndef FINALE_H
#define FINALE_H

#include <stdbool.h>

#include <SDL3/SDL.h>

#include "game.h"
#include "render_game.h"

/*
 * The closing scene after the Black Halo falls (story.md, "Finale").
 *
 * The jet afterburns off the top of the screen and the picture fades to
 * black. "Days later", it fades back in on a small house at dusk, drawn top
 * down in pixel art like the rest of the game: Mercer walks up the path,
 * his family comes out, his daughter runs to hug him, and they all meet on
 * the porch for a group hug and two last lines.
 */

#define SCENE_W	240	/* scene canvas, texels */
#define SCENE_H	160
#define FINALE_HEARTS	16

typedef enum {
	FINALE_DEPART,		/* jet streaks off the top of the screen */
	FINALE_FADE_OUT,
	FINALE_BLACK,		/* "Days later." */
	FINALE_ARRIVE,		/* fade in; Mercer walks up, family comes out */
	FINALE_DAUGHTER_HUG,
	FINALE_WALK_TOGETHER,
	FINALE_GROUP_HUG,
	FINALE_TALK,		/* the two closing lines */
	FINALE_LINGER,
	FINALE_FADE_FINAL,
	FINALE_DONE,
} finale_stage_t;

typedef enum {
	ACTOR_MERCER,
	ACTOR_ANNA,
	ACTOR_LILY,
	ACTOR_SON,
	ACTOR_COUNT,
} actor_id_t;

typedef struct {
	vec2_t pos;		/* where the feet are, scene texels */
	vec2_t target;		/* walks here at `speed` */
	float speed;		/* texels per second */
	bool facing_up;		/* back to the camera */
	bool visible;
} actor_t;

typedef struct {
	vec2_t pos;
	float life;		/* seconds left */
	bool active;
} heart_t;

typedef struct {
	SDL_Renderer *renderer;
	SDL_Texture *ground;	/* grass, path, house: built once */
	SDL_Texture *canvas;	/* low-res target the scene is drawn into */

	finale_stage_t stage;
	float t;		/* seconds in the current stage */
	float time;		/* seconds since the finale started */
	actor_t actors[ACTOR_COUNT];
	bool door_open;
	heart_t hearts[FINALE_HEARTS];
	float heart_timer;

	float shout_time;	/* seconds since Lily's shout; <0 before it */
	int line;		/* closing line being shown */
	float shown;		/* characters of it typed out */
	float line_time;
} finale_t;

/* Build the scene's textures. Returns false with SDL_GetError() set. */
bool finale_init(finale_t *f, SDL_Renderer *r);

void finale_quit(finale_t *f);

/* Begin, with the game's jet still on screen. */
void finale_start(finale_t *f);

/* Advance the scene; drives `rg` while the jet is still on screen. */
void finale_update(finale_t *f, render_game_t *rg, float dt);

/* Space/Enter: finish or move past a closing line. */
void finale_advance(finale_t *f);

bool finale_done(const finale_t *f);

/* Draw the current moment of the finale (does not present). */
void finale_draw(finale_t *f, render_game_t *rg);

#endif /* FINALE_H */
