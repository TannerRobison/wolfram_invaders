#include "wolfram_frontend.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define MIN_STEPS_PER_SEC 1.0
#define MAX_STEPS_PER_SEC 480.0

static const wf_step_fn STEP_FNS[256] = {
    rule0, rule1, rule2, rule3, rule4, rule5, rule6, rule7,
    rule8, rule9, rule10, rule11, rule12, rule13, rule14, rule15,
    rule16, rule17, rule18, rule19, rule20, rule21, rule22, rule23,
    rule24, rule25, rule26, rule27, rule28, rule29, rule30, rule31,
    rule32, rule33, rule34, rule35, rule36, rule37, rule38, rule39,
    rule40, rule41, rule42, rule43, rule44, rule45, rule46, rule47,
    rule48, rule49, rule50, rule51, rule52, rule53, rule54, rule55,
    rule56, rule57, rule58, rule59, rule60, rule61, rule62, rule63,
    rule64, rule65, rule66, rule67, rule68, rule69, rule70, rule71,
    rule72, rule73, rule74, rule75, rule76, rule77, rule78, rule79,
    rule80, rule81, rule82, rule83, rule84, rule85, rule86, rule87,
    rule88, rule89, rule90, rule91, rule92, rule93, rule94, rule95,
    rule96, rule97, rule98, rule99, rule100, rule101, rule102, rule103,
    rule104, rule105, rule106, rule107, rule108, rule109, rule110, rule111,
    rule112, rule113, rule114, rule115, rule116, rule117, rule118, rule119,
    rule120, rule121, rule122, rule123, rule124, rule125, rule126, rule127,
    rule128, rule129, rule130, rule131, rule132, rule133, rule134, rule135,
    rule136, rule137, rule138, rule139, rule140, rule141, rule142, rule143,
    rule144, rule145, rule146, rule147, rule148, rule149, rule150, rule151,
    rule152, rule153, rule154, rule155, rule156, rule157, rule158, rule159,
    rule160, rule161, rule162, rule163, rule164, rule165, rule166, rule167,
    rule168, rule169, rule170, rule171, rule172, rule173, rule174, rule175,
    rule176, rule177, rule178, rule179, rule180, rule181, rule182, rule183,
    rule184, rule185, rule186, rule187, rule188, rule189, rule190, rule191,
    rule192, rule193, rule194, rule195, rule196, rule197, rule198, rule199,
    rule200, rule201, rule202, rule203, rule204, rule205, rule206, rule207,
    rule208, rule209, rule210, rule211, rule212, rule213, rule214, rule215,
    rule216, rule217, rule218, rule219, rule220, rule221, rule222, rule223,
    rule224, rule225, rule226, rule227, rule228, rule229, rule230, rule231,
    rule232, rule233, rule234, rule235, rule236, rule237, rule238, rule239,
    rule240, rule241, rule242, rule243, rule244, rule245, rule246, rule247,
    rule248, rule249, rule250, rule251, rule252, rule253, rule254, rule255,
};

wf_step_fn wf_step_for_rule(uint8_t rule)
{
    return STEP_FNS[rule];
}

const wolfram_rule_info_t *wf_notable_info(uint8_t rule)
{
    for (int id = 0; id < WOLFRAM_RULE_COUNT; id++) {
        const wolfram_rule_info_t *info = wolfram_rule_info((wolfram_rule_id_t)id);
        if (info && info->number == rule)
            return info;
    }
    return NULL;
}

bool wf_view_create(wf_view_t *v, const char *title, int win_w, int win_h,
                    size_t width, size_t rows)
{
    memset(v, 0, sizeof *v);
    v->width = width;
    v->rows = rows;
    v->edge = WOLFRAM_EDGE_WRAP;
    v->seed = (uint32_t)SDL_GetTicksNS() | 1u;
    v->show_overlay = true;
    v->steps_per_sec = 30.0;
    v->alive_argb = 0xFFF2F2F2u;
    v->dead_argb = 0xFF101418u;

    if (width == 0 || rows == 0 || width > INT_MAX || rows > INT_MAX ||
        width > SIZE_MAX / rows)
        return SDL_SetError("invalid grid size %zux%zu", width, rows);

    v->grid = malloc(width * rows);
    if (!v->grid)
        return SDL_OutOfMemory();

    if (!SDL_CreateWindowAndRenderer(title, win_w, win_h, SDL_WINDOW_RESIZABLE,
                                     &v->window, &v->renderer))
        return false;
    SDL_SetRenderVSync(v->renderer, 1);
    SDL_SetRenderDrawBlendMode(v->renderer, SDL_BLENDMODE_BLEND);

    v->texture = SDL_CreateTexture(v->renderer, SDL_PIXELFORMAT_ARGB8888,
                                   SDL_TEXTUREACCESS_STREAMING,
                                   (int)width, (int)rows);
    if (!v->texture)
        return false;
    SDL_SetTextureScaleMode(v->texture, SDL_SCALEMODE_NEAREST);

    wf_view_set_rule(v, 30);
    return true;
}

void wf_view_destroy(wf_view_t *v)
{
    free(v->grid);
    if (v->texture)
        SDL_DestroyTexture(v->texture);
    if (v->renderer)
        SDL_DestroyRenderer(v->renderer);
    if (v->window)
        SDL_DestroyWindow(v->window);
    memset(v, 0, sizeof *v);
}

void wf_view_regenerate(wf_view_t *v)
{
    wf_step_fn step = wf_step_for_rule(v->rule);

    wolfram_init_row(v->grid, v->width, v->init, v->seed);
    for (size_t g = 1; g < v->rows; g++)
        step(v->grid + (g - 1) * v->width, v->grid + g * v->width, v->width, v->edge);
    v->last_step_ns = SDL_GetTicksNS();

    const wolfram_rule_info_t *info = wf_notable_info(v->rule);
    char title[160];
    if (info)
        SDL_snprintf(title, sizeof title, "%s - %s", info->name, info->description);
    else
        SDL_snprintf(title, sizeof title, "Rule %u", (unsigned)v->rule);
    SDL_SetWindowTitle(v->window, title);
}

void wf_view_set_rule(wf_view_t *v, uint8_t rule)
{
    const wolfram_rule_info_t *info = wf_notable_info(rule);
    v->rule = rule;
    v->init = info ? info->suggested_init : WOLFRAM_INIT_SINGLE;
    wf_view_regenerate(v);
}

void wf_view_advance(wf_view_t *v)
{
    wf_step_fn step = wf_step_for_rule(v->rule);

    if (v->rows < 2) {
        uint8_t *tmp = malloc(v->width);
        if (!tmp)
            return;
        step(v->grid, tmp, v->width, v->edge);
        memcpy(v->grid, tmp, v->width);
        free(tmp);
        return;
    }

    memmove(v->grid, v->grid + v->width, (v->rows - 1) * v->width);
    const uint8_t *prev = v->grid + (v->rows - 2) * v->width;
    uint8_t *last = v->grid + (v->rows - 1) * v->width;
    step(prev, last, v->width, v->edge);
}

void wf_view_update(wf_view_t *v, Uint64 now_ns)
{
    if (v->paused) {
        v->last_step_ns = now_ns;
        return;
    }

    Uint64 interval = (Uint64)(SDL_NS_PER_SECOND / v->steps_per_sec);
    /* Cap catch-up so a stall (e.g. window drag) doesn't spin for seconds. */
    int budget = (int)v->rows;
    while (now_ns - v->last_step_ns >= interval && budget-- > 0) {
        wf_view_advance(v);
        v->last_step_ns += interval;
    }
    if (budget <= 0)
        v->last_step_ns = now_ns;
}

static bool upload_grid(wf_view_t *v)
{
    void *pixels;
    int pitch;
    if (!SDL_LockTexture(v->texture, NULL, &pixels, &pitch))
        return false;

    for (size_t y = 0; y < v->rows; y++) {
        Uint32 *dst = (Uint32 *)((Uint8 *)pixels + y * (size_t)pitch);
        const uint8_t *src = v->grid + y * v->width;
        for (size_t x = 0; x < v->width; x++)
            dst[x] = src[x] ? v->alive_argb : v->dead_argb;
    }

    SDL_UnlockTexture(v->texture);
    return true;
}

/* Largest rect with square cells that fits the output, centered. */
static SDL_FRect grid_dest_rect(const wf_view_t *v)
{
    int out_w = 0, out_h = 0;
    SDL_GetCurrentRenderOutputSize(v->renderer, &out_w, &out_h);

    float cell = SDL_min((float)out_w / (float)v->width,
                         (float)out_h / (float)v->rows);
    SDL_FRect r;
    r.w = cell * (float)v->width;
    r.h = cell * (float)v->rows;
    r.x = ((float)out_w - r.w) * 0.5f;
    r.y = ((float)out_h - r.h) * 0.5f;
    return r;
}

/* The rule's lookup table as Wolfram draws it: each 3-cell neighbourhood
 * (111 down to 000) with the cell it produces underneath. */
static void draw_rule_icon(const wf_view_t *v, float x, float y, float cell)
{
    const float gap = cell;
    for (int p = 7; p >= 0; p--) {
        float px = x + (float)(7 - p) * (3.0f * cell + gap);
        for (int b = 0; b < 3; b++) {
            bool alive = (p >> (2 - b)) & 1;
            SDL_FRect c = { px + (float)b * cell, y, cell, cell };
            SDL_SetRenderDrawColor(v->renderer, alive ? 242 : 16, alive ? 242 : 20,
                                   alive ? 242 : 24, 255);
            SDL_RenderFillRect(v->renderer, &c);
        }
        bool out = (v->rule >> p) & 1;
        SDL_FRect c = { px + cell, y + cell, cell, cell };
        SDL_SetRenderDrawColor(v->renderer, out ? 242 : 16, out ? 242 : 20,
                               out ? 242 : 24, 255);
        SDL_RenderFillRect(v->renderer, &c);

        SDL_FRect border = { px, y, 3.0f * cell, 2.0f * cell };
        SDL_SetRenderDrawColor(v->renderer, 90, 90, 90, 255);
        SDL_RenderRect(v->renderer, &border);
    }
}

static void draw_overlay(const wf_view_t *v)
{
    const wolfram_rule_info_t *info = wf_notable_info(v->rule);
    const float line = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE + 4.0f;
    const float pad = 8.0f;
    const float icon_cell = 8.0f;

    int out_w = 0;
    SDL_GetCurrentRenderOutputSize(v->renderer, &out_w, NULL);
    SDL_SetRenderDrawColor(v->renderer, 0, 0, 0, 170);
    SDL_FRect bg = { 0.0f, 0.0f, (float)out_w, pad * 3.0f + line * 5.0f + icon_cell * 2.0f };
    SDL_RenderFillRect(v->renderer, &bg);

    SDL_SetRenderDrawColor(v->renderer, 255, 255, 255, 255);
    float y = pad;
    SDL_RenderDebugTextFormat(v->renderer, pad, y, "Rule %u%s",
                              (unsigned)v->rule, v->paused ? "  [paused]" : "");
    y += line;
    SDL_RenderDebugText(v->renderer, pad, y, info ? info->description : "");
    y += line;
    SDL_RenderDebugTextFormat(v->renderer, pad, y,
                              "%zux%zu cells  init: %s  edge: %s  speed: %.0f gen/s  seed: %08x",
                              v->width, v->rows,
                              v->init == WOLFRAM_INIT_SINGLE ? "single" : "random",
                              v->edge == WOLFRAM_EDGE_WRAP ? "wrap" : "zero",
                              v->steps_per_sec, (unsigned)v->seed);
    y += line + pad * 0.5f;

    draw_rule_icon(v, pad, y, icon_cell);
    y += icon_cell * 2.0f + pad;

    SDL_SetRenderDrawColor(v->renderer, 170, 170, 170, 255);
    SDL_RenderDebugText(v->renderer, pad, y,
                        "left/right rule -/+1  pgup/pgdn -/+16  p pick rule  1-5 notable rules");
    y += line;
    SDL_RenderDebugText(v->renderer, pad, y,
                        "space pause  n step  r reseed  i init  e edge  up/down speed  h hide  esc quit");
}

/* Small centered "pick a rule" popup opened with 'p'. */
static void draw_prompt(const wf_view_t *v)
{
    const float ch = SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE;
    const float line = ch + 8.0f;
    const float pad = 14.0f;
    const float box_w = 40.0f * ch + pad * 2.0f;
    const float box_h = pad * 2.0f + line * 5.0f;

    int out_w = 0, out_h = 0;
    SDL_GetCurrentRenderOutputSize(v->renderer, &out_w, &out_h);
    SDL_FRect box = { ((float)out_w - box_w) * 0.5f, ((float)out_h - box_h) * 0.5f,
                      box_w, box_h };

    SDL_SetRenderDrawColor(v->renderer, 24, 28, 34, 240);
    SDL_RenderFillRect(v->renderer, &box);
    SDL_SetRenderDrawColor(v->renderer, 150, 150, 150, 255);
    SDL_RenderRect(v->renderer, &box);

    float x = box.x + pad;
    float y = box.y + pad;
    SDL_SetRenderDrawColor(v->renderer, 255, 255, 255, 255);
    SDL_RenderDebugText(v->renderer, x, y, "Show rule");
    y += line;
    SDL_RenderDebugText(v->renderer, x, y, "Enter a rule number (0-255):");
    y += line;

    SDL_FRect field = { x - 4.0f, y - 4.0f, box_w - pad * 2.0f + 8.0f, ch + 8.0f };
    SDL_SetRenderDrawColor(v->renderer, 8, 10, 12, 255);
    SDL_RenderFillRect(v->renderer, &field);
    SDL_SetRenderDrawColor(v->renderer, 255, 255, 255, 255);
    bool cursor_on = (SDL_GetTicks() / 500) % 2 == 0;
    SDL_RenderDebugTextFormat(v->renderer, x, y, "%s%s", v->prompt_text, cursor_on ? "_" : "");
    y += line;

    if (v->prompt_error[0]) {
        SDL_SetRenderDrawColor(v->renderer, 255, 60, 60, 255);
        SDL_RenderDebugText(v->renderer, x, y, v->prompt_error);
    }
    y += line;

    SDL_SetRenderDrawColor(v->renderer, 170, 170, 170, 255);
    SDL_RenderDebugText(v->renderer, x, y, "enter: show   esc: close");
}

void wf_view_render(wf_view_t *v)
{
    SDL_SetRenderDrawColor(v->renderer, 0, 0, 0, 255);
    SDL_RenderClear(v->renderer);

    if (upload_grid(v)) {
        SDL_FRect dst = grid_dest_rect(v);
        SDL_RenderTexture(v->renderer, v->texture, NULL, &dst);
    }
    if (v->show_overlay)
        draw_overlay(v);
    if (v->prompt_open)
        draw_prompt(v);

    SDL_RenderPresent(v->renderer);
}

static void open_prompt(wf_view_t *v)
{
    v->prompt_open = true;
    v->prompt_text[0] = '\0';
    v->prompt_error[0] = '\0';
    SDL_StartTextInput(v->window);
}

static void close_prompt(wf_view_t *v)
{
    v->prompt_open = false;
    SDL_StopTextInput(v->window);
}

/* Validate the typed text; show the rule and close on success, otherwise set
 * prompt_error and leave the popup open for another try. */
static void submit_prompt(wf_view_t *v)
{
    const char *s = v->prompt_text;
    while (*s == ' ')
        s++;
    size_t len = SDL_strlen(s);
    while (len > 0 && s[len - 1] == ' ')
        len--;

    if (len == 0) {
        SDL_snprintf(v->prompt_error, sizeof v->prompt_error, "Please enter a number.");
        return;
    }

    size_t i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    bool is_int = i < len;
    for (size_t j = i; j < len; j++)
        if (s[j] < '0' || s[j] > '9')
            is_int = false;

    if (!is_int) {
        SDL_snprintf(v->prompt_error, sizeof v->prompt_error,
                     "\"%.*s\" is not an integer.", (int)len, s);
        return;
    }

    /* More than 4 digits can't be in range; skip the parse to avoid overflow. */
    long n = len - i > 4 ? -1 : SDL_strtol(s, NULL, 10);
    if (n < 0 || n > 255) {
        SDL_snprintf(v->prompt_error, sizeof v->prompt_error,
                     "%.*s is out of range (0-255).", (int)len, s);
        return;
    }

    close_prompt(v);
    wf_view_set_rule(v, (uint8_t)n);
}

static void handle_prompt_event(wf_view_t *v, const SDL_Event *e)
{
    if (e->type == SDL_EVENT_TEXT_INPUT) {
        size_t have = SDL_strlen(v->prompt_text);
        size_t add = SDL_strlen(e->text.text);
        if (have + add < sizeof v->prompt_text)
            SDL_memcpy(v->prompt_text + have, e->text.text, add + 1);
        return;
    }
    if (e->type != SDL_EVENT_KEY_DOWN)
        return;

    switch (e->key.key) {
    case SDLK_ESCAPE:
        close_prompt(v);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        submit_prompt(v);
        break;
    case SDLK_BACKSPACE: {
        /* Drop one UTF-8 code point. */
        size_t n = SDL_strlen(v->prompt_text);
        while (n > 0 && (v->prompt_text[--n] & 0xC0) == 0x80)
            ;
        v->prompt_text[n] = '\0';
        break;
    }
    default:
        break;
    }
}

bool wf_view_handle_event(wf_view_t *v, const SDL_Event *e)
{
    if (e->type == SDL_EVENT_QUIT)
        return false;
    if (v->prompt_open) {
        handle_prompt_event(v, e);
        return true;
    }
    if (e->type != SDL_EVENT_KEY_DOWN)
        return true;

    SDL_Keycode key = e->key.key;

    if (key >= SDLK_1 && key < SDLK_1 + WOLFRAM_RULE_COUNT) {
        wf_view_set_rule(v, wolfram_rule_info((wolfram_rule_id_t)(key - SDLK_1))->number);
        return true;
    }

    switch (key) {
    case SDLK_ESCAPE:
    case SDLK_Q:
        return false;
    case SDLK_RIGHT:
        wf_view_set_rule(v, (uint8_t)(v->rule + 1));
        break;
    case SDLK_LEFT:
        wf_view_set_rule(v, (uint8_t)(v->rule - 1));
        break;
    case SDLK_PAGEDOWN:
        wf_view_set_rule(v, (uint8_t)(v->rule + 16));
        break;
    case SDLK_PAGEUP:
        wf_view_set_rule(v, (uint8_t)(v->rule - 16));
        break;
    case SDLK_P:
        open_prompt(v);
        break;
    case SDLK_SPACE:
        if (!e->key.repeat)
            v->paused = !v->paused;
        break;
    case SDLK_N:
        wf_view_advance(v);
        break;
    case SDLK_R:
        v->seed = (uint32_t)SDL_GetTicksNS() | 1u;
        wf_view_regenerate(v);
        break;
    case SDLK_I:
        v->init = v->init == WOLFRAM_INIT_SINGLE ? WOLFRAM_INIT_RANDOM : WOLFRAM_INIT_SINGLE;
        wf_view_regenerate(v);
        break;
    case SDLK_E:
        v->edge = v->edge == WOLFRAM_EDGE_WRAP ? WOLFRAM_EDGE_ZERO : WOLFRAM_EDGE_WRAP;
        wf_view_regenerate(v);
        break;
    case SDLK_UP:
        v->steps_per_sec = SDL_min(v->steps_per_sec * 1.5, MAX_STEPS_PER_SEC);
        break;
    case SDLK_DOWN:
        v->steps_per_sec = SDL_max(v->steps_per_sec / 1.5, MIN_STEPS_PER_SEC);
        break;
    case SDLK_H:
        v->show_overlay = !v->show_overlay;
        break;
    default:
        break;
    }
    return true;
}
