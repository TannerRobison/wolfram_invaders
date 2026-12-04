#include "menu.h"

#include <math.h>
#include <stdlib.h>

#include <SDL3/SDL_main.h>

#include "ui_text.h"

#define DEDICATION_FADE_IN   1.5f
#define DEDICATION_HOLD      3.5f
#define DEDICATION_FADE_OUT  1.0f
#define SCREEN_FADE          0.3f   /* black fade-in when a screen opens */
#define RESULTS_DELAY        1.8f   /* let the final explosion play out */
#define HEART_COUNT          16

static const float PI = 3.14159265f;

static const SDL_Color WHITE = { 255, 255, 255, 255 };
static const SDL_Color DIM   = { 140, 140, 140, 255 };

/* Monochrome jet for the title screen. */
static const rg_jet_style_t TITLE_JET = { {
    [RG_PART_BODY]    = { 1.0f, 1.0f, 1.0f, 1.0f },
    [RG_PART_WING]    = { 0.75f, 0.75f, 0.75f, 1.0f },
    [RG_PART_COCKPIT] = { 0.0f, 0.0f, 0.0f, 1.0f },
    [RG_PART_FLAME]   = { 1.0f, 1.0f, 1.0f, 0.8f },
} };

static float clamp01(float t)
{
    return t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
}

static SDL_Color with_alpha(SDL_Color c, float a)
{
    c.a = (Uint8)(255.0f * clamp01(a));
    return c;
}

static void output_size(const menu_app_t *app, float *w, float *h)
{
    int iw = 0, ih = 0;
    SDL_GetCurrentRenderOutputSize(app->rg.renderer, &iw, &ih);
    *w = (float)iw;
    *h = (float)ih;
}

/* ---- hearts ------------------------------------------------------------ */

void menu_draw_heart(SDL_Renderer *r, float cx, float cy, float size, float angle,
                     SDL_FColor color)
{
    /* Classic heart curve; x in [-16, 16], y in [-12, 17] once flipped so the
     * point is at the bottom. Fan from (0, 2), from which it's star-shaped. */
    enum { SEGMENTS = 40 };
    SDL_Vertex v[SEGMENTS * 3];
    float k = size / 17.0f, cs = cosf(angle), sn = sinf(angle);
    SDL_FPoint pts[SEGMENTS + 1];

    for (int i = 0; i <= SEGMENTS; i++) {
        float t = 2.0f * PI * (float)i / SEGMENTS;
        float s = sinf(t);
        float x = 16.0f * s * s * s;
        float y = -(13.0f * cosf(t) - 5.0f * cosf(2.0f * t) - 2.0f * cosf(3.0f * t) - cosf(4.0f * t));
        y -= 2.0f;
        pts[i] = (SDL_FPoint){ cx + (x * cs - y * sn) * k, cy + (x * sn + y * cs) * k };
    }
    for (int i = 0; i < SEGMENTS; i++) {
        v[i * 3 + 0] = (SDL_Vertex){ { cx, cy }, color, { 0, 0 } };
        v[i * 3 + 1] = (SDL_Vertex){ pts[i], color, { 0, 0 } };
        v[i * 3 + 2] = (SDL_Vertex){ pts[i + 1], color, { 0, 0 } };
    }
    SDL_RenderGeometry(r, NULL, v, SEGMENTS * 3, NULL, 0);
}

/* ---- screens ----------------------------------------------------------- */

void menu_set_screen(menu_app_t *app, screen_t s)
{
    app->screen = s;
    app->t = 0.0f;
    app->selected = 0;
    app->item_count = 0;
    app->rg.paused = s != SCREEN_PLAYING && s != SCREEN_FINALE;
}

static void start_game(menu_app_t *app)
{
    app->rg.config = game_config_for(app->difficulty);
    rg_reset(&app->rg);
    story_reset(&app->story);
    app->over_t = 0.0f;
    menu_set_screen(app, SCREEN_PLAYING);
}

/* Labels for the current screen's menu; returns how many. */
static int menu_items(const menu_app_t *app, char labels[MENU_MAX_ITEMS][48])
{
    int n = 0;
    switch (app->screen) {
    case SCREEN_MAIN:
        SDL_strlcpy(labels[n++], "Fly", 48);
        SDL_snprintf(labels[n++], 48, "Difficulty  <  %s  >", game_difficulty_name(app->difficulty));
        SDL_strlcpy(labels[n++], "Controls", 48);
        SDL_strlcpy(labels[n++], "Quit", 48);
        break;
    case SCREEN_CONTROLS:
        SDL_strlcpy(labels[n++], "Back", 48);
        break;
    case SCREEN_PAUSED:
        SDL_strlcpy(labels[n++], "Resume", 48);
        SDL_strlcpy(labels[n++], "Restart", 48);
        SDL_strlcpy(labels[n++], "Main menu", 48);
        SDL_strlcpy(labels[n++], "Quit", 48);
        break;
    case SCREEN_RESULTS:
        SDL_strlcpy(labels[n++], "Fly again", 48);
        SDL_strlcpy(labels[n++], "Main menu", 48);
        break;
    default:
        break;
    }
    return n;
}

static void change_difficulty(menu_app_t *app, int step)
{
    int d = ((int)app->difficulty + step + GAME_DIFFICULTY_COUNT) % GAME_DIFFICULTY_COUNT;
    app->difficulty = (game_difficulty_t)d;
}

static void activate(menu_app_t *app, int item)
{
    switch (app->screen) {
    case SCREEN_MAIN:
        if (item == 0)
            start_game(app);
        else if (item == 1)
            change_difficulty(app, 1);
        else if (item == 2)
            menu_set_screen(app, SCREEN_CONTROLS);
        else if (item == 3)
            app->running = false;
        break;
    case SCREEN_CONTROLS:
        menu_set_screen(app, SCREEN_MAIN);
        app->selected = 2;
        break;
    case SCREEN_PAUSED:
        if (item == 0)
            menu_set_screen(app, SCREEN_PLAYING);
        else if (item == 1)
            start_game(app);
        else if (item == 2)
            menu_set_screen(app, SCREEN_MAIN);
        else if (item == 3)
            app->running = false;
        break;
    case SCREEN_RESULTS:
        if (item == 0)
            start_game(app);
        else
            menu_set_screen(app, SCREEN_MAIN);
        break;
    default:
        break;
    }
}

/* Esc on each screen. */
static void go_back(menu_app_t *app)
{
    switch (app->screen) {
    case SCREEN_CONTROLS:
        activate(app, 0);
        break;
    case SCREEN_PAUSED:
        menu_set_screen(app, SCREEN_PLAYING);
        break;
    case SCREEN_RESULTS:
        menu_set_screen(app, SCREEN_MAIN);
        break;
    default:
        break;
    }
}

/* ---- events ------------------------------------------------------------ */

static bool in_rect(const SDL_FRect *r, float x, float y)
{
    return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

static void handle_menu_key(menu_app_t *app, SDL_Keycode key)
{
    char labels[MENU_MAX_ITEMS][48];
    int n = menu_items(app, labels);

    switch (key) {
    case SDLK_UP:
    case SDLK_W:
    case SDLK_K:
        if (n > 0)
            app->selected = (app->selected + n - 1) % n;
        break;
    case SDLK_DOWN:
    case SDLK_S:
    case SDLK_J:
        if (n > 0)
            app->selected = (app->selected + 1) % n;
        break;
    case SDLK_LEFT:
    case SDLK_A:
    case SDLK_H:
    case SDLK_RIGHT:
    case SDLK_D:
    case SDLK_L:
        if (app->screen == SCREEN_MAIN && app->selected == 1)
            change_difficulty(app, key == SDLK_LEFT || key == SDLK_A || key == SDLK_H ? -1 : 1);
        break;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
    case SDLK_SPACE:
        if (n > 0)
            activate(app, app->selected);
        break;
    case SDLK_ESCAPE:
    case SDLK_P:
        if (key == SDLK_ESCAPE || app->screen == SCREEN_PAUSED)
            go_back(app);
        break;
    default:
        break;
    }
}

void menu_handle_event(menu_app_t *app, const SDL_Event *e, game_input_t *in)
{
    if (e->type == SDL_EVENT_QUIT) {
        app->running = false;
        return;
    }

    if (app->screen == SCREEN_DEDICATION) {
        /* Any key or click skips, after a moment so a stray press doesn't. */
        bool press = (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) ||
                     e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        if (press && app->t > 0.4f)
            menu_set_screen(app, SCREEN_MAIN);
        return;
    }

    if (app->screen == SCREEN_FINALE) {
        bool key = e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat;
        if (key && e->key.key == SDLK_ESCAPE)
            menu_set_screen(app, SCREEN_RESULTS);       /* skip the scene */
        else if ((key && (e->key.key == SDLK_SPACE || e->key.key == SDLK_RETURN ||
                          e->key.key == SDLK_KP_ENTER)) ||
                 (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                  e->button.button == SDL_BUTTON_LEFT))
            finale_advance(&app->finale);
        return;
    }

    if (app->screen == SCREEN_PLAYING) {
        bool key = e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat;
        bool next = (key && (e->key.key == SDLK_SPACE || e->key.key == SDLK_RETURN ||
                             e->key.key == SDLK_KP_ENTER)) ||
                    (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                     e->button.button == SDL_BUTTON_LEFT);
        if (key && (e->key.key == SDLK_ESCAPE || e->key.key == SDLK_P) &&
            app->rg.game.status != GAME_OVER)
            menu_set_screen(app, SCREEN_PAUSED);
        else if (next && story_advance(&app->story, &app->rg.game))
            return;
        else
            rg_handle_event(&app->rg, e, in);
        return;
    }

    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat) {
        handle_menu_key(app, e->key.key);
    } else if (e->type == SDL_EVENT_KEY_DOWN && e->key.repeat &&
               (e->key.key == SDLK_UP || e->key.key == SDLK_DOWN ||
                e->key.key == SDLK_W || e->key.key == SDLK_S ||
                e->key.key == SDLK_K || e->key.key == SDLK_J)) {
        handle_menu_key(app, e->key.key);
    } else if (e->type == SDL_EVENT_MOUSE_MOTION) {
        for (int i = 0; i < app->item_count; i++)
            if (in_rect(&app->item_rects[i], e->motion.x, e->motion.y))
                app->selected = i;
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN && e->button.button == SDL_BUTTON_LEFT) {
        for (int i = 0; i < app->item_count; i++)
            if (in_rect(&app->item_rects[i], e->button.x, e->button.y)) {
                app->selected = i;
                activate(app, i);
                break;
            }
    }
}

/* ---- update ------------------------------------------------------------ */

void menu_update(menu_app_t *app, const game_input_t *in, float dt)
{
    app->t += dt;

    switch (app->screen) {
    case SCREEN_DEDICATION:
        if (app->t >= DEDICATION_FADE_IN + DEDICATION_HOLD + DEDICATION_FADE_OUT)
            menu_set_screen(app, SCREEN_MAIN);
        break;
    case SCREEN_PLAYING:
        rg_update(&app->rg, in, dt);
        story_update(&app->story, &app->rg.game, dt);
        if (app->rg.game.status == GAME_OVER && (app->over_t += dt) >= RESULTS_DELAY)
            menu_set_screen(app, SCREEN_RESULTS);
        else if (app->rg.game.status == GAME_WON && story_ending_done(&app->story)) {
            finale_start(&app->finale);
            menu_set_screen(app, SCREEN_FINALE);
        }
        break;
    case SCREEN_FINALE:
        finale_update(&app->finale, &app->rg, dt);
        if (finale_done(&app->finale))
            menu_set_screen(app, SCREEN_RESULTS);
        break;
    default:
        break;
    }
}

/* ---- drawing ----------------------------------------------------------- */

/* Centered list of the current screen's items starting at y; records hit
 * boxes for the mouse. The highlighted item is white and bracketed. */
static void draw_items(menu_app_t *app, float cx, float y, float alpha)
{
    char labels[MENU_MAX_ITEMS][48];
    int n = menu_items(app, labels);
    float line = ui_text_height(UI_FONT_BODY) + 18.0f;

    app->item_count = n;
    for (int i = 0; i < n; i++) {
        bool sel = i == app->selected;
        float w = ui_text_width(UI_FONT_BODY, labels[i]);
        ui_text_draw(UI_FONT_BODY, cx, y, UI_ALIGN_CENTER, with_alpha(sel ? WHITE : DIM, alpha),
                     labels[i]);
        if (sel) {
            ui_text_draw(UI_FONT_BODY, cx - w * 0.5f - 24.0f, y, UI_ALIGN_RIGHT,
                         with_alpha(WHITE, alpha), ">");
            ui_text_draw(UI_FONT_BODY, cx + w * 0.5f + 24.0f, y, UI_ALIGN_LEFT,
                         with_alpha(WHITE, alpha), "<");
        }
        app->item_rects[i] = (SDL_FRect){ cx - w * 0.5f - 40.0f, y - 6.0f, w + 80.0f, line };
        y += line;
    }
}

static void draw_footer(const menu_app_t *app, const char *text)
{
    float w, h;
    output_size(app, &w, &h);
    ui_text_draw(UI_FONT_HUD, w * 0.5f, h - 40.0f, UI_ALIGN_CENTER, DIM, text);
}

/* Black over everything that fades out over SCREEN_FADE after a switch. */
static void draw_fade_in(const menu_app_t *app, float duration)
{
    float a = 1.0f - app->t / duration;
    if (a <= 0.0f)
        return;
    float w, h;
    output_size(app, &w, &h);
    SDL_FRect all = { 0.0f, 0.0f, w, h };
    SDL_SetRenderDrawColor(app->rg.renderer, 0, 0, 0, (Uint8)(255.0f * a));
    SDL_RenderFillRect(app->rg.renderer, &all);
}

static void draw_dedication(menu_app_t *app)
{
    SDL_Renderer *r = app->rg.renderer;
    float w, h;
    output_size(app, &w, &h);
    float cx = w * 0.5f, cy = h * 0.5f, t = app->t;

    float alpha;
    if (t < DEDICATION_FADE_IN)
        alpha = t / DEDICATION_FADE_IN;
    else if (t < DEDICATION_FADE_IN + DEDICATION_HOLD)
        alpha = 1.0f;
    else
        alpha = 1.0f - (t - DEDICATION_FADE_IN - DEDICATION_HOLD) / DEDICATION_FADE_OUT;
    alpha = clamp01(alpha);
    alpha = alpha * alpha * (3.0f - 2.0f * alpha);

    const char *line1 = "dedicated to my lovely wife,";
    float line1_h = ui_text_height(UI_FONT_DEDICATION);
    float name_h = ui_text_height(UI_FONT_NAME);
    float block_h = line1_h + 12.0f + name_h;
    float top = cy - block_h * 0.5f;

    ui_text_draw(UI_FONT_DEDICATION, cx, top, UI_ALIGN_CENTER, with_alpha(WHITE, alpha), line1);
    ui_text_draw(UI_FONT_NAME, cx, top + line1_h + 12.0f, UI_ALIGN_CENTER,
                 with_alpha(WHITE, alpha), "Hadwa");

    /* A slowly turning ring of hearts, each gently beating out of step. */
    float text_w = ui_text_width(UI_FONT_DEDICATION, line1);
    float rx = text_w * 0.5f + 90.0f, ry = block_h * 0.5f + 90.0f;
    for (int i = 0; i < HEART_COUNT; i++) {
        float a = 2.0f * PI * (float)i / HEART_COUNT + t * 0.12f;
        float beat = 1.0f + 0.12f * sinf(t * 3.0f + (float)i * 0.9f);
        float size = (i % 2 ? 11.0f : 17.0f) * beat;
        float twinkle = 0.65f + 0.35f * sinf(t * 1.7f + (float)i * 1.3f);
        menu_draw_heart(r, cx + cosf(a) * rx, cy + sinf(a) * ry, size,
                        0.25f * sinf((float)i * 2.1f),
                        (SDL_FColor){ 1.0f, 1.0f, 1.0f, alpha * twinkle });
    }
    /* And one under her name. */
    float beat = 1.0f + 0.1f * sinf(t * 3.0f);
    menu_draw_heart(r, cx, top + block_h + 34.0f, 14.0f * beat, 0.0f,
                    (SDL_FColor){ 1.0f, 1.0f, 1.0f, alpha });
}

static void draw_main(menu_app_t *app)
{
    float w, h;
    output_size(app, &w, &h);
    float cx = w * 0.5f;

    rg_draw_jet(app->rg.renderer, &TITLE_JET, cx, h * 0.17f, 0.0f, 34.0f, 1.0f,
                0.9f + 0.2f * sinf(app->t * 30.0f));
    ui_text_draw(UI_FONT_TITLE, cx, h * 0.25f, UI_ALIGN_CENTER, WHITE, "WOLFRAM INVADERS");
    ui_text_draw(UI_FONT_HUD, cx, h * 0.25f + ui_text_height(UI_FONT_TITLE) + 4.0f,
                 UI_ALIGN_CENTER, DIM, "a jet shooter over a wolfram rule 30 world");
    draw_items(app, cx, h * 0.5f, 1.0f);
    draw_footer(app, "w/s or j/k choose    a/d or h/l change    enter select");
}

static void draw_controls(menu_app_t *app)
{
    static const char *const rows[][2] = {
        { "W A S D / arrows", "fly" },
        { "J  (hold)", "guns" },
        { "H", "missile" },
        { "R", "reload - the C-130 resupplies you" },
        { "Space / Enter", "next line of dialogue" },
        { "Esc / P", "pause menu" },
    };
    float w, h;
    output_size(app, &w, &h);
    float cx = w * 0.5f, y = h * 0.22f;

    ui_text_draw(UI_FONT_HEADING, cx, y, UI_ALIGN_CENTER, WHITE, "CONTROLS");
    y += ui_text_height(UI_FONT_HEADING) + 36.0f;
    float line = ui_text_height(UI_FONT_BODY) + 14.0f;
    for (size_t i = 0; i < SDL_arraysize(rows); i++) {
        ui_text_draw(UI_FONT_BODY, cx - 30.0f, y, UI_ALIGN_RIGHT, WHITE, rows[i][0]);
        ui_text_draw(UI_FONT_BODY, cx + 30.0f, y, UI_ALIGN_LEFT, DIM, rows[i][1]);
        y += line;
    }
    draw_items(app, cx, y + 40.0f, 1.0f);
    draw_footer(app, "enter or esc to go back");
}

static void draw_paused(menu_app_t *app)
{
    float w, h;
    output_size(app, &w, &h);
    SDL_FRect all = { 0.0f, 0.0f, w, h };
    float a = clamp01(app->t / 0.15f);
    SDL_SetRenderDrawColor(app->rg.renderer, 0, 0, 0, (Uint8)(190.0f * a));
    SDL_RenderFillRect(app->rg.renderer, &all);

    float cx = w * 0.5f;
    ui_text_draw(UI_FONT_HEADING, cx, h * 0.3f, UI_ALIGN_CENTER, with_alpha(WHITE, a), "PAUSED");
    draw_items(app, cx, h * 0.3f + ui_text_height(UI_FONT_HEADING) + 40.0f, a);
    draw_footer(app, "esc to resume");
}

static void draw_results(menu_app_t *app)
{
    const game_t *g = &app->rg.game;
    const game_stats_t *st = &g->stats;
    float w, h;
    output_size(app, &w, &h);
    float cx = w * 0.5f, y = h * 0.16f;

    ui_text_draw(UI_FONT_HEADING, cx, y, UI_ALIGN_CENTER, WHITE,
                 g->status == GAME_WON ? "WELCOME HOME" : "MISSION OVER");
    y += ui_text_height(UI_FONT_HEADING) + 36.0f;

    int secs = (int)st->time_survived;
    float accuracy = st->bullets_fired > 0
                         ? 100.0f * (float)st->bullets_hit / (float)st->bullets_fired : 0.0f;
    char vals[9][32];
    SDL_snprintf(vals[0], 32, "%s", game_difficulty_name(g->config.difficulty));
    SDL_snprintf(vals[1], 32, "%d", g->wave);
    SDL_snprintf(vals[2], 32, "%d", st->waves_cleared);
    SDL_snprintf(vals[3], 32, "%d", st->enemies_killed);
    SDL_snprintf(vals[4], 32, "%.0f%%", (double)accuracy);
    SDL_snprintf(vals[5], 32, "%d", st->missiles_fired);
    SDL_snprintf(vals[6], 32, "%d", st->damage_taken);
    SDL_snprintf(vals[7], 32, "%d", st->powerups_collected);
    SDL_snprintf(vals[8], 32, "%d:%02d", secs / 60, secs % 60);
    static const char *const labels[9] = {
        "difficulty", "wave reached", "waves cleared", "enemies destroyed",
        "accuracy", "missiles fired", "damage taken", "power-ups collected", "time survived",
    };

    float line = ui_text_height(UI_FONT_BODY) + 10.0f, half = 210.0f;
    for (int i = 0; i < 9; i++) {
        ui_text_draw(UI_FONT_BODY, cx - half, y, UI_ALIGN_LEFT, DIM, labels[i]);
        ui_text_draw(UI_FONT_BODY, cx + half, y, UI_ALIGN_RIGHT, WHITE, vals[i]);
        y += line;
    }
    draw_items(app, cx, y + 36.0f, 1.0f);
    draw_footer(app, "w/s or j/k choose    enter select");
}

void menu_draw(menu_app_t *app)
{
    SDL_Renderer *r = app->rg.renderer;

    if (app->screen == SCREEN_PLAYING || app->screen == SCREEN_PAUSED) {
        rg_draw(&app->rg, true);
        story_draw(&app->story, r, app->rg.view);
    } else {
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
    }

    switch (app->screen) {
    case SCREEN_DEDICATION:
        draw_dedication(app);
        break;
    case SCREEN_MAIN:
        draw_main(app);
        draw_fade_in(app, SCREEN_FADE);
        break;
    case SCREEN_CONTROLS:
        draw_controls(app);
        draw_fade_in(app, SCREEN_FADE);
        break;
    case SCREEN_PLAYING:
        draw_fade_in(app, 0.6f);
        break;
    case SCREEN_PAUSED:
        draw_paused(app);
        break;
    case SCREEN_FINALE:
        finale_draw(&app->finale, &app->rg);
        break;
    case SCREEN_RESULTS:
        draw_results(app);
        draw_fade_in(app, 0.6f);
        break;
    }

    SDL_RenderPresent(r);
}

/* ---- setup ------------------------------------------------------------- */

bool menu_app_init(menu_app_t *app, uint32_t seed)
{
    SDL_memset(app, 0, sizeof *app);
    app->difficulty = GAME_DIFFICULTY_NORMAL;
    app->running = true;

    if (!rg_create(&app->rg, "Wolfram Invaders", 1200, 800, seed))
        return false;
    if (!ui_text_init(app->rg.renderer))
        return false;
    if (!finale_init(&app->finale, app->rg.renderer))
        return false;
    menu_set_screen(app, SCREEN_DEDICATION);
    return true;
}

void menu_app_quit(menu_app_t *app)
{
    finale_quit(&app->finale);
    ui_text_quit();
    rg_destroy(&app->rg);
}

/* ---- ./wolfram_invaders ------------------------------------------------ */

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return EXIT_FAILURE;
    }

    static menu_app_t app;   /* large (game pools, clouds); keep off the stack */
    if (!menu_app_init(&app, (uint32_t)SDL_GetTicksNS() | 1u)) {
        SDL_Log("startup failed: %s", SDL_GetError());
        menu_app_quit(&app);
        SDL_Quit();
        return EXIT_FAILURE;
    }

    Uint64 last = SDL_GetTicksNS();
    while (app.running) {
        game_input_t in = { 0 };
        SDL_Event e;
        while (SDL_PollEvent(&e))
            menu_handle_event(&app, &e, &in);
        if (app.screen == SCREEN_PLAYING)
            rg_sample_input(&in);

        Uint64 now = SDL_GetTicksNS();
        float dt = (float)(now - last) / (float)SDL_NS_PER_SECOND;
        last = now;

        menu_update(&app, &in, SDL_min(dt, 0.1f));
        menu_draw(&app);
    }

    menu_app_quit(&app);
    SDL_Quit();
    return EXIT_SUCCESS;
}
