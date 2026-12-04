#include "ui_text.h"

#include <stdarg.h>

#include <SDL3_ttf/SDL_ttf.h>

static const struct {
    const char *file;
    float size;
} FONT_SPECS[UI_FONT_COUNT] = {
    [UI_FONT_HUD]        = { "IBMPlexMono-SemiBold.ttf",    13.0f },
    [UI_FONT_BODY]       = { "IBMPlexMono-Regular.ttf",     20.0f },
    [UI_FONT_HEADING]    = { "IBMPlexMono-SemiBold.ttf",    30.0f },
    [UI_FONT_TITLE]      = { "IBMPlexMono-SemiBold.ttf",    58.0f },
    [UI_FONT_DEDICATION] = { "IBMPlexMono-LightItalic.ttf", 30.0f },
    [UI_FONT_NAME]       = { "IBMPlexMono-LightItalic.ttf", 64.0f },
    [UI_FONT_SPEAKER]    = { "IBMPlexMono-SemiBold.ttf",    20.0f },
    [UI_FONT_DIALOGUE]   = { "IBMPlexMono-Regular.ttf",     18.0f },
    [UI_FONT_NARRATION]  = { "IBMPlexMono-LightItalic.ttf", 18.0f },
};

static TTF_Font *fonts[UI_FONT_COUNT];
static TTF_TextEngine *engine;
static TTF_Text *scratch;       /* reused for every draw */

bool ui_text_init(SDL_Renderer *renderer)
{
    if (!TTF_Init())
        return false;

    const char *base = SDL_GetBasePath();
    for (int i = 0; i < UI_FONT_COUNT; i++) {
        char path[1024];
        SDL_snprintf(path, sizeof path, "%sfonts/%s", base ? base : "", FONT_SPECS[i].file);
        fonts[i] = TTF_OpenFont(path, FONT_SPECS[i].size);
        if (!fonts[i])
            return false;
    }

    engine = TTF_CreateRendererTextEngine(renderer);
    if (!engine)
        return false;
    scratch = TTF_CreateText(engine, fonts[UI_FONT_BODY], "", 0);
    return scratch != NULL;
}

void ui_text_quit(void)
{
    if (scratch)
        TTF_DestroyText(scratch);
    if (engine)
        TTF_DestroyRendererTextEngine(engine);
    for (int i = 0; i < UI_FONT_COUNT; i++)
        if (fonts[i])
            TTF_CloseFont(fonts[i]);
    SDL_memset(fonts, 0, sizeof fonts);
    scratch = NULL;
    engine = NULL;
    TTF_Quit();
}

float ui_text_draw(ui_font_t font, float x, float y, ui_align_t align,
                   SDL_Color color, const char *text)
{
    if (!scratch || !text || !*text)
        return 0.0f;

    TTF_SetTextFont(scratch, fonts[font]);
    TTF_SetTextString(scratch, text, 0);
    TTF_SetTextColor(scratch, color.r, color.g, color.b, color.a);

    int w = 0, h = 0;
    TTF_GetTextSize(scratch, &w, &h);
    if (align == UI_ALIGN_CENTER)
        x -= (float)w * 0.5f;
    else if (align == UI_ALIGN_RIGHT)
        x -= (float)w;
    TTF_DrawRendererText(scratch, SDL_roundf(x), SDL_roundf(y));
    return (float)w;
}

float ui_text_drawf(ui_font_t font, float x, float y, ui_align_t align,
                    SDL_Color color, const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return ui_text_draw(font, x, y, align, color, buf);
}

float ui_text_width(ui_font_t font, const char *text)
{
    int w = 0, h = 0;
    if (!fonts[font] || !TTF_GetStringSize(fonts[font], text, 0, &w, &h))
        return 0.0f;
    return (float)w;
}

float ui_text_height(ui_font_t font)
{
    return fonts[font] ? (float)TTF_GetFontHeight(fonts[font]) : 0.0f;
}
