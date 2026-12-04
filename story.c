#include "story.h"

#include <string.h>

#include "ui_text.h"

#define CHARS_PER_SEC	45.0f	/* typewriter speed */
#define BOX_FADE	0.25f	/* seconds for the box to fade in */
#define BOX_MARGIN	14.0f
#define BOX_PAD		14.0f
#define WRAP_LINES	8
#define WRAP_LEN	160
#define PORTRAIT_SIZE	16	/* sprite is 16x16 pixels */

#define LINES(a)	{ a, (int)(sizeof(a) / sizeof((a)[0])) }

/* ---- script ------------------------------------------------------------ */

static const story_line_t INTRO_LINES[] = {
	{ SPEAKER_NARRATOR, "Pre-dawn. A single jet climbs out of a burning airfield." },
	{ SPEAKER_OVERWATCH, "Lantern, Overwatch. Confirm you're airborne." },
	{ SPEAKER_MERCER, "Airborne. The field's gone. Everyone on it's gone." },
	{ SPEAKER_OVERWATCH, "I know. I'm sorry." },
	{ SPEAKER_MERCER, "Six years, Overwatch. I buried four wingmen out here. I stopped counting the rest." },
	{ SPEAKER_OVERWATCH, "Then listen. The ceasefire went through at midnight. Command is pulling everyone home." },
	{ SPEAKER_MERCER, "Home." },
	{ SPEAKER_OVERWATCH, "There's one corridor left open. North, through their airspace, to the border. If you make it across, you're out." },
	{ SPEAKER_MERCER, "And if I don't?" },
	{ SPEAKER_OVERWATCH, "Then the war ends without you. Nobody comes looking." },
	{ SPEAKER_MERCER, "...My daughter was two when I left. She won't know my face." },
	{ SPEAKER_OVERWATCH, "Then go show it to her. Bandits rising off the deck. They didn't get the memo, Lantern, or they don't care." },
	{ SPEAKER_MERCER, "Weapons free." },
};

static const story_line_t JOURNEY1_LINES[] = {
	{ SPEAKER_OVERWATCH, "Splash confirmed. More climbing out of the valley." },
	{ SPEAKER_MERCER, "They're kids, Overwatch. Their jets are held together with tape." },
	{ SPEAKER_OVERWATCH, "They still shoot real bullets. Keep moving." },
};

static const story_line_t JOURNEY2_LINES[] = {
	{ SPEAKER_MERCER, "The ground's all ash down there. I think I bombed that town. Year two, maybe three." },
	{ SPEAKER_OVERWATCH, "Eyes up, Lantern." },
	{ SPEAKER_MERCER, "I don't remember its name. I should remember its name." },
};

static const story_line_t JOURNEY3_LINES[] = {
	{ SPEAKER_MERCER, "Overwatch, what's your name? Your real one." },
	{ SPEAKER_OVERWATCH, "Doesn't matter." },
	{ SPEAKER_MERCER, "Six years you've been in my ear. It matters to me." },
	{ SPEAKER_OVERWATCH, "...Ask me again when you're across." },
};

static const story_line_t JOURNEY4_LINES[] = {
	{ SPEAKER_OVERWATCH, "Lantern, I've lost contact with the other corridors. Every flight that tried to run them." },
	{ SPEAKER_MERCER, "How many?" },
	{ SPEAKER_OVERWATCH, "Thirty-one aircraft. You're the only one still on my scope." },
	{ SPEAKER_MERCER, "Then don't take your eyes off it." },
};

static const story_line_t JOURNEY5_LINES[] = {
	{ SPEAKER_MERCER, "Fuel's under a third. Left engine's running hot." },
	{ SPEAKER_OVERWATCH, "Tanker's holding past the border. It won't cross. It can't." },
	{ SPEAKER_MERCER, "So I make it, or I glide into the dirt." },
	{ SPEAKER_OVERWATCH, "You make it." },
};

static const story_line_t JOURNEY6_LINES[] = {
	{ SPEAKER_MERCER, "Do you think they'll want me back? After all this?" },
	{ SPEAKER_OVERWATCH, "I think they kept a light on for six years." },
	{ SPEAKER_MERCER, "I'm not the man who left." },
	{ SPEAKER_OVERWATCH, "Nobody out here is. Fly." },
};

static const story_line_t JOURNEY7_LINES[] = {
	{ SPEAKER_MERCER, "There's blood on the canopy. Not sure it's mine." },
	{ SPEAKER_OVERWATCH, "Talk to me, Lantern. Stay with me." },
	{ SPEAKER_MERCER, "I'm here. I'm still here." },
	{ SPEAKER_OVERWATCH, "Good. Because you're closer than anyone's ever gotten." },
};

static const story_line_t JOURNEY8_LINES[] = {
	{ SPEAKER_OVERWATCH, "Border's on my scope." },
	{ SPEAKER_MERCER, "Then why does my gut say this is where it ends?" },
	{ SPEAKER_OVERWATCH, "Because something massive just lit up between you and it." },
};

static const story_line_t BOSS_WARNING_LINES[] = {
	{ SPEAKER_OVERWATCH, "Contact. It's the Black Halo. The thing that burned your airfield." },
	{ SPEAKER_MERCER, "It's been hunting us since the start." },
	{ SPEAKER_OVERWATCH, "It's the last thing they've got. And the last thing standing between you and home." },
	{ SPEAKER_MERCER, "Then it dies here. Or I do." },
	{ SPEAKER_OVERWATCH, "Not you. Not today. Bring it down, Lantern." },
};

/* The scene that follows is in finale.c. */
static const story_line_t ENDING_LINES[] = {
	{ SPEAKER_NARRATOR, "The Black Halo splits apart and falls burning into the clouds." },
	{ SPEAKER_OVERWATCH, "Target destroyed. You're across the border, Jack. The name's Daniel. Now go home." },
	{ SPEAKER_MERCER, "Thanks, Daniel. Going home." },
};

static const story_beat_t INTRO = LINES(INTRO_LINES);
static const story_beat_t BOSS_WARNING = LINES(BOSS_WARNING_LINES);
static const story_beat_t ENDING = LINES(ENDING_LINES);

static const story_beat_t JOURNEY[8] = {
	LINES(JOURNEY1_LINES), LINES(JOURNEY2_LINES),
	LINES(JOURNEY3_LINES), LINES(JOURNEY4_LINES),
	LINES(JOURNEY5_LINES), LINES(JOURNEY6_LINES),
	LINES(JOURNEY7_LINES), LINES(JOURNEY8_LINES),
};

/* Journey beats (1-based) used per difficulty, in order; see story.md. */
static const int EASY_BEATS[] = { 1 };
static const int NORMAL_BEATS[] = { 1, 4, 7 };
static const int HARD_BEATS[] = { 1, 2, 3, 4, 5, 6, 7, 8 };

/* ---- schedule ---------------------------------------------------------- */

const story_beat_t *story_beat_after_wave(const game_config_t *cfg, int wave)
{
	const int *beats;
	int count;

	/* Beats follow even waves before the final (boss) wave. */
	if (cfg->final_wave <= 0 || wave <= 0 || wave % 2 != 0 ||
	    wave >= cfg->final_wave)
		return NULL;

	/* The last even wave before the boss always gets the warning. */
	if (wave == (cfg->final_wave - 1) / 2 * 2)
		return &BOSS_WARNING;

	switch (cfg->difficulty) {
	case GAME_DIFFICULTY_EASY:
		beats = EASY_BEATS;
		count = (int)SDL_arraysize(EASY_BEATS);
		break;
	case GAME_DIFFICULTY_HARD:
		beats = HARD_BEATS;
		count = (int)SDL_arraysize(HARD_BEATS);
		break;
	default:
		beats = NORMAL_BEATS;
		count = (int)SDL_arraysize(NORMAL_BEATS);
		break;
	}

	int i = wave / 2 - 1;
	if (i >= count)
		return NULL;
	return &JOURNEY[beats[i] - 1];
}

/* ---- playback ---------------------------------------------------------- */

void story_reset(story_t *s)
{
	memset(s, 0, sizeof(*s));
}

static void start_beat(story_t *s, game_t *g, const story_beat_t *beat)
{
	s->beat = beat;
	s->line = 0;
	s->shown = 0.0f;
	s->time = 0.0f;
	game_hold_waves(g, true);
}

void story_update(story_t *s, game_t *g, float dt)
{
	if (s->beat) {
		s->shown += CHARS_PER_SEC * dt;
		s->time += dt;
		return;
	}

	if (!s->intro_started && g->status == GAME_PLAYING) {
		s->intro_started = true;
		start_beat(s, g, &INTRO);
		return;
	}

	if (g->status == GAME_WON && !s->ending_started) {
		s->ending_started = true;
		start_beat(s, g, &ENDING);
		return;
	}

	/* A wave was just cleared: play its beat, if it has one. */
	if (g->status != GAME_PLAYING || game_enemy_count(g) > 0 ||
	    g->stats.waves_cleared <= s->handled_wave)
		return;
	s->handled_wave = g->stats.waves_cleared;

	const story_beat_t *beat = story_beat_after_wave(&g->config,
							 s->handled_wave);
	if (beat)
		start_beat(s, g, beat);
}

bool story_advance(story_t *s, game_t *g)
{
	if (!s->beat)
		return false;

	float len = (float)strlen(s->beat->lines[s->line].text);
	if (s->shown < len) {
		s->shown = len;
		return true;
	}

	s->line++;
	s->shown = 0.0f;
	if (s->line < s->beat->count)
		return true;

	if (s->beat == &ENDING)
		s->ending_done = true;
	s->beat = NULL;
	game_hold_waves(g, false);
	return true;
}

bool story_active(const story_t *s)
{
	return s->beat != NULL;
}

bool story_ending_done(const story_t *s)
{
	return s->ending_done;
}

/* ---- portraits --------------------------------------------------------- */

/* 16x16 pixel art, one character per pixel; '.' is the box behind. */
static const char *const MERCER_ART[PORTRAIT_SIZE] = {
	"................",
	"....hhhhhhhh....",
	"...hhhhhhhhhh...",
	"..hhhhhhhhhhhh..",
	"..hHHHHHHHHHHh..",
	".hhvvvvvvvvvvhh.",
	".hhvVVvvvvvvvhh.",
	".hhvvvvvvvvvvhh.",
	".hhSssssssssShh.",
	".hhSsmmmmmmsShh.",
	"..hSmmmmmmmmSh..",
	"...kmmggggmmk...",
	"....kmmggmmk....",
	"..ooookggkoooo..",
	".oooooookoooooo.",
	".oooooookoooooo.",
};

static const char *const OVERWATCH_ART[PORTRAIT_SIZE] = {
	"................",
	".....dddddd.....",
	"....dddddddd....",
	"...dddddddddd...",
	"..bdssssssssdb..",
	"..bssssssssssb..",
	".bbsseesseessbb.",
	".bbssssssssssbb.",
	".bbssssSssssssbb",
	"..bssssssssssb..",
	"...ssskkkksrrb..",
	"....ssssssss....",
	".....ksssssk....",
	"...uuuuwwuuuu...",
	"..uuuuuwwuuuuu..",
	".uuuuuuuuuuuuuu.",
};

static const char *const ANNA_ART[PORTRAIT_SIZE] = {
	"....aaaaaaaa....",
	"...aaaaaaaaaa...",
	"..aaaaaaaaaaaa..",
	"..aaAsssssssAa..",
	".aaAssssssssAaa.",
	".aaAseesseesAaa.",
	".aaAssssssssAaa.",
	".aaAsssSssssAaa.",
	".aaAsslllllsAaa.",
	".aaaAssssssAaaa.",
	".aaaaAssssAaaaa.",
	".aaaappssppaaaa.",
	".aaappppppppaaa.",
	"..aappppppppaa..",
	"...pppppppppp...",
	"..pppppppppppp..",
};

/* Eight years old: pigtails with pink ribbons. */
static const char *const LILY_ART[PORTRAIT_SIZE] = {
	"................",
	"................",
	"................",
	".....aaaaaa.....",
	"....aaaaaaaa....",
	"..r.aaaaaaaa.r..",
	".aa.aAssssAa.aa.",
	".aa.asessesa.aa.",
	".aa.assssssa.aa.",
	".aa.assllssa.aa.",
	".aa..ssssss..aa.",
	"..a...ssss...a..",
	".....pppppp.....",
	"....pppwwppp....",
	"...pppppppppp...",
	"...pppppppppp...",
};

static SDL_Color rgb(Uint8 r, Uint8 g, Uint8 b)
{
	return (SDL_Color){ r, g, b, 255 };
}

static SDL_Color portrait_color(speaker_t who, char ch)
{
	switch (who) {
	case SPEAKER_MERCER:
		switch (ch) {
		case 'h': return rgb(107, 120, 89);	/* olive helmet */
		case 'H': return rgb(77, 87, 64);
		case 'v': return rgb(191, 140, 38);	/* gold visor */
		case 'V': return rgb(255, 230, 153);
		case 's': return rgb(222, 171, 133);
		case 'S': return rgb(178, 128, 97);
		case 'm': return rgb(115, 115, 115);	/* oxygen mask */
		case 'g': return rgb(64, 64, 64);
		case 'o': return rgb(84, 97, 71);	/* flight suit */
		default:  return rgb(20, 20, 20);
		}
	case SPEAKER_OVERWATCH:
		switch (ch) {
		case 'd': return rgb(51, 38, 26);	/* hair */
		case 's': return rgb(204, 153, 115);
		case 'S': return rgb(166, 120, 89);
		case 'e': return rgb(26, 26, 26);
		case 'b': return rgb(38, 38, 38);	/* headset */
		case 'r': return rgb(217, 38, 38);	/* mic */
		case 'k': return rgb(89, 38, 31);
		case 'u': return rgb(64, 89, 140);	/* uniform */
		case 'w': return rgb(240, 240, 240);
		default:  return rgb(20, 20, 20);
		}
	case SPEAKER_LILY:
		switch (ch) {
		case 'a': return rgb(140, 84, 38);	/* hair */
		case 'A': return rgb(102, 61, 28);
		case 's': return rgb(242, 199, 166);
		case 'e': return rgb(51, 77, 102);
		case 'l': return rgb(217, 115, 128);
		case 'r': return rgb(230, 77, 102);	/* ribbons */
		case 'p': return rgb(140, 191, 242);	/* shirt */
		case 'w': return rgb(245, 245, 245);
		default:  return rgb(20, 20, 20);
		}
	default:			/* Anna */
		switch (ch) {
		case 'a': return rgb(115, 64, 31);	/* hair */
		case 'A': return rgb(77, 41, 20);
		case 's': return rgb(237, 191, 153);
		case 'S': return rgb(204, 153, 120);
		case 'e': return rgb(38, 64, 89);
		case 'l': return rgb(217, 102, 115);
		case 'p': return rgb(242, 204, 89);	/* sundress */
		default:  return rgb(20, 20, 20);
		}
	}
}

static const char *const *portrait_art(speaker_t who)
{
	switch (who) {
	case SPEAKER_MERCER:	return MERCER_ART;
	case SPEAKER_OVERWATCH:	return OVERWATCH_ART;
	case SPEAKER_LILY:	return LILY_ART;
	default:		return ANNA_ART;
	}
}

static const char *speaker_name(speaker_t who)
{
	switch (who) {
	case SPEAKER_MERCER:	return "MERCER";
	case SPEAKER_OVERWATCH:	return "OVERWATCH";
	case SPEAKER_ANNA:	return "ANNA";
	case SPEAKER_LILY:	return "LILY";
	default:		return "";
	}
}

static void draw_portrait(SDL_Renderer *r, speaker_t who, SDL_FRect frame,
			  float alpha)
{
	const char *const *art = portrait_art(who);
	float px = SDL_floorf(frame.w / PORTRAIT_SIZE);
	float x0 = frame.x + SDL_floorf((frame.w - px * PORTRAIT_SIZE) / 2);
	float y0 = frame.y + SDL_floorf((frame.h - px * PORTRAIT_SIZE) / 2);

	for (int y = 0; y < PORTRAIT_SIZE; y++) {
		for (int x = 0; x < PORTRAIT_SIZE; x++) {
			if (art[y][x] == '.')
				continue;
			SDL_Color c = portrait_color(who, art[y][x]);
			SDL_FRect cell = { x0 + x * px, y0 + y * px, px, px };

			SDL_SetRenderDrawColor(r, c.r, c.g, c.b,
					       (Uint8)(255 * alpha));
			SDL_RenderFillRect(r, &cell);
		}
	}

	SDL_SetRenderDrawColor(r, 255, 255, 255, (Uint8)(255 * alpha));
	SDL_RenderRect(r, &frame);
}

/* ---- text -------------------------------------------------------------- */

/*
 * Greedy word wrap of `text` into lines no wider than `width` pixels.
 * Returns the number of lines written to `out`.
 */
static int wrap_text(ui_font_t font, const char *text, float width,
		     char out[WRAP_LINES][WRAP_LEN])
{
	int lines = 0;
	char cur[WRAP_LEN] = "";

	while (*text && lines < WRAP_LINES) {
		char word[WRAP_LEN];
		char next[WRAP_LEN * 2];
		size_t len = strcspn(text, " ");

		if (len >= WRAP_LEN)
			len = WRAP_LEN - 1;
		memcpy(word, text, len);
		word[len] = '\0';
		text += len;
		while (*text == ' ')
			text++;

		SDL_snprintf(next, sizeof(next), "%s%s%s", cur,
			     cur[0] ? " " : "", word);
		if (cur[0] && ui_text_width(font, next) > width) {
			SDL_strlcpy(out[lines++], cur, WRAP_LEN);
			SDL_strlcpy(cur, word, sizeof(cur));
		} else {
			SDL_strlcpy(cur, next, sizeof(cur));
		}
	}
	if (cur[0] && lines < WRAP_LINES)
		SDL_strlcpy(out[lines++], cur, WRAP_LEN);
	return lines;
}

/* Draw wrapped text with only the first `shown` characters typed out. */
static void draw_typed(ui_font_t font, const char *text, float shown,
		       SDL_FRect area, SDL_Color color)
{
	char lines[WRAP_LINES][WRAP_LEN];
	int count = wrap_text(font, text, area.w, lines);
	int left = (int)shown;
	float y = area.y;

	for (int i = 0; i < count && left > 0; i++) {
		char part[WRAP_LEN];
		int len = (int)strlen(lines[i]);
		int n = left < len ? left : len;

		memcpy(part, lines[i], n);
		part[n] = '\0';
		ui_text_draw(font, area.x, y, UI_ALIGN_LEFT, color, part);
		left -= len + 1;	/* +1 for the space the wrap removed */
		y += ui_text_height(font) + 4;
	}
}

/* Blinking "next" cue at the bottom right once the line is typed out. */
static void draw_next_cue(SDL_Renderer *r, SDL_FRect box, float alpha,
			  float time)
{
	if (SDL_fmodf(time, 1.0f) > 0.65f)
		return;

	float x = box.x + box.w - BOX_PAD;
	float y = box.y + box.h - BOX_PAD - 10;
	SDL_FColor c = { 1, 1, 1, alpha };
	SDL_Vertex v[3] = {
		{ { x - 12, y }, c, { 0, 0 } },
		{ { x, y }, c, { 0, 0 } },
		{ { x - 6, y + 8 }, c, { 0, 0 } },
	};

	ui_text_draw(UI_FONT_HUD, x - 20, y - 4, UI_ALIGN_RIGHT,
		     (SDL_Color){ 150, 150, 150, (Uint8)(255 * alpha) },
		     "space");
	SDL_RenderGeometry(r, NULL, v, 3, NULL, 0);
}

/* ---- dialogue box ------------------------------------------------------ */

void story_draw(const story_t *s, SDL_Renderer *r, SDL_FRect view)
{
	if (!s->beat)
		return;

	const story_line_t *line = &s->beat->lines[s->line];

	story_draw_line(r, view, line->speaker, line->text, s->shown,
			SDL_min(1.0f, s->time / BOX_FADE), s->time, true);
}

void story_draw_line(SDL_Renderer *r, SDL_FRect view, speaker_t who,
		     const char *text_str, float shown, float alpha, float time,
		     bool cue)
{
	Uint8 a = (Uint8)(255 * alpha);
	SDL_Color white = { 255, 255, 255, a };
	SDL_FRect box;

	/* Bottom left, just under half the width and about a third high. */
	box.w = SDL_floorf(view.w * 0.46f);
	box.h = SDL_floorf(SDL_max(view.h * 0.3f, 170.0f));
	box.x = view.x + BOX_MARGIN;
	box.y = view.y + view.h - box.h - BOX_MARGIN;

	SDL_SetRenderDrawColor(r, 0, 0, 0, a);
	SDL_RenderFillRect(r, &box);
	SDL_SetRenderDrawColor(r, 255, 255, 255, a);
	SDL_RenderRect(r, &box);

	SDL_FRect text = {
		box.x + BOX_PAD, box.y + BOX_PAD,
		box.w - 2 * BOX_PAD, box.h - 2 * BOX_PAD,
	};

	if (who == SPEAKER_NARRATOR) {
		draw_typed(UI_FONT_NARRATION, text_str, shown, text,
			   (SDL_Color){ 190, 190, 190, a });
	} else {
		float side = box.h - 2 * BOX_PAD;
		SDL_FRect frame = { text.x, text.y, side, side };

		draw_portrait(r, who, frame, alpha);

		text.x += side + BOX_PAD;
		text.w -= side + BOX_PAD;
		ui_text_draw(UI_FONT_SPEAKER, text.x, text.y, UI_ALIGN_LEFT,
			     white, speaker_name(who));

		float name_h = ui_text_height(UI_FONT_SPEAKER) + 8;
		text.y += name_h;
		text.h -= name_h;
		draw_typed(UI_FONT_DIALOGUE, text_str, shown, text, white);
	}

	if (cue && shown >= (float)strlen(text_str))
		draw_next_cue(r, box, alpha, time);
}
