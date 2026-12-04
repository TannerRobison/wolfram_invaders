#ifndef UI_TEXT_H
#define UI_TEXT_H

#include <stdbool.h>

#include <SDL3/SDL.h>

/*
 * IBM Plex Mono text for the game, via SDL3_ttf's renderer text engine
 * (glyphs are cached in an atlas, so drawing the same strings every frame is
 * cheap). Fonts load from fonts/ next to the executable.
 */

typedef enum {
    UI_FONT_HUD,          /* SemiBold 13: in-game labels */
    UI_FONT_BODY,         /* Regular 20: menu items, results */
    UI_FONT_HEADING,      /* SemiBold 30: screen headings */
    UI_FONT_TITLE,        /* SemiBold 58: game title */
    UI_FONT_DEDICATION,   /* Light Italic 30 */
    UI_FONT_NAME,         /* Light Italic 64: the dedication's name */
    UI_FONT_SPEAKER,      /* SemiBold 20: dialogue speaker names */
    UI_FONT_DIALOGUE,     /* Regular 18: dialogue lines */
    UI_FONT_NARRATION,    /* Light Italic 18: story stage directions */
    UI_FONT_COUNT
} ui_font_t;

typedef enum {
    UI_ALIGN_LEFT,
    UI_ALIGN_CENTER,
    UI_ALIGN_RIGHT
} ui_align_t;

/* Load every font for `renderer`. Returns false with SDL_GetError() set. */
bool ui_text_init(SDL_Renderer *renderer);

void ui_text_quit(void);

/* Draw `text` with its top edge at y; x is its left, center or right edge
 * per `align`. Returns the drawn width in pixels. */
float ui_text_draw(ui_font_t font, float x, float y, ui_align_t align,
                   SDL_Color color, const char *text);

/* printf-style ui_text_draw(). */
float ui_text_drawf(ui_font_t font, float x, float y, ui_align_t align,
                    SDL_Color color, SDL_PRINTF_FORMAT_STRING const char *fmt, ...)
    SDL_PRINTF_VARARG_FUNC(6);

float ui_text_width(ui_font_t font, const char *text);

/* Line height in pixels. */
float ui_text_height(ui_font_t font);

#endif /* UI_TEXT_H */
