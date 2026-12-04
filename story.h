#ifndef STORY_H
#define STORY_H

#include <stdbool.h>

#include <SDL3/SDL.h>

#include "game.h"

/*
 * "The Long Way Home": the dialogue between waves, from story.md.
 *
 * story_update() watches the game and starts a beat when one is due: the
 * intro before wave 1, a beat after every even wave, and the ending once
 * the game is won. While a beat plays the next wave is held. Lines type
 * out; story_advance() finishes the current line or moves to the next.
 */

typedef enum {
	SPEAKER_NARRATOR,	/* stage direction: no portrait, italic */
	SPEAKER_MERCER,
	SPEAKER_OVERWATCH,
	SPEAKER_ANNA,
	SPEAKER_LILY,
} speaker_t;

typedef struct {
	speaker_t speaker;
	const char *text;
} story_line_t;

typedef struct {
	const story_line_t *lines;
	int count;
} story_beat_t;

typedef struct {
	const story_beat_t *beat;	/* beat playing, or NULL */
	int line;			/* index into beat->lines */
	float shown;			/* characters of the line typed so far */
	float time;			/* seconds since the beat started */
	int handled_wave;		/* last cleared wave checked for a beat */
	bool intro_started;
	bool ending_started;
	bool ending_done;
} story_t;

/* Ready for a new game. */
void story_reset(story_t *s);

/* Start any beat that is due and advance the typewriter. */
void story_update(story_t *s, game_t *g, float dt);

/*
 * Finish typing the current line, or move to the next one, ending the beat
 * (and releasing the held wave) after the last. Returns false if no beat
 * is playing.
 */
bool story_advance(story_t *s, game_t *g);

bool story_active(const story_t *s);

/* The ending has been read to the last line. */
bool story_ending_done(const story_t *s);

/* The beat that plays after clearing `wave`, or NULL. See story.md. */
const story_beat_t *story_beat_after_wave(const game_config_t *cfg, int wave);

/* Dialogue box at the bottom left of `view` (screen pixels). */
void story_draw(const story_t *s, SDL_Renderer *r, SDL_FRect view);

/*
 * Draw one line in the dialogue box, with the first `shown` characters
 * typed out. With `cue`, a blinking (by `time`, seconds) prompt shows once
 * the line is typed out. For scenes that run their own dialogue, like the
 * finale.
 */
void story_draw_line(SDL_Renderer *r, SDL_FRect view, speaker_t who,
		     const char *text, float shown, float alpha, float time,
		     bool cue);

#endif /* STORY_H */
