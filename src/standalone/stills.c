/* stills.c - see app.h: without a window, a flight by the options, and a picture */
#include "app.h"
#include "ui_sdl.h"

#include <string.h>

static void say_where(const OhbFlight *f, int steps) {
    const OhbShip *s = &f->ship;
    SDL_Log("step %d: at %.3f %.3f %.3f, pitch %.1f bank %.1f heading %.1f, %.2f units a second", steps,
            s->at[0] / 65536.0, s->at[1] / 65536.0, s->at[2] / 65536.0, s->angle[0] * 360.0 / 65536, s->angle[1] * 360.0 / 65536,
            s->angle[2] * 360.0 / 65536, s->speed[2] / 65536.0);
}
/* One of its pictures, as the film has it but for its size, and what is heard of it till then, or of all of it. */
static int film_alone(App *a) {
    const Args *g = &a->args;
    SDL_Surface *s = SDL_CreateSurface(g->w, g->h, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer *r = s ? SDL_CreateSoftwareRenderer(s) : NULL;
    int n = 0;
    while (r && ohb_films_step(&a->films, n ? 1.0 / STEPS : 0) && (g->run <= 0.0f || n < g->run * STEPS)) ohb_audio_write(a->audio), n++;
    SDL_Log("%s: %.2f seconds", g->film, (double)n / STEPS);
    if (r && g->shot) SDL_RenderClear(r), ohb_films_draw(&a->films, r, g->w, g->h), SDL_RenderPresent(r);
    const int ok = r && (!g->shot || SDL_SavePNG(s, g->shot));
    ohb_films_end(&a->films), SDL_DestroyRenderer(r), SDL_DestroySurface(s);
    return !ok;
}
/* What there is to see now, with the display if that was asked for. */
typedef struct { SDL_Surface *page; SDL_Renderer *over; SDL_IOStream *frames; } Sheet;
static int still(App *a, Sheet *p) {
    const Args *g = &a->args;
    if (!p->page && (p->page = SDL_CreateSurface(g->w, g->h, SDL_PIXELFORMAT_ARGB8888)) && g->display) p->over = SDL_CreateSoftwareRenderer(p->page);
    SDL_Surface *s = p->page && app_picture(a, 1.0f, g->w, g->h) ? ohb_draw_read(a->draw) : NULL;
    const int ok = s && SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE) && SDL_SetSurfaceClipRect(p->page, NULL) /* the display's last one */ &&
                   SDL_BlitSurface(s, NULL, p->page, NULL);
    const OhbCanvas *canvas = ok && p->over && !a->cinema.kind ? ui_sdl_begin(p->over, g->w, g->h) : NULL;
    if (canvas) {
        const OhbDisplay d = app_display(a, 1.0f, (float)g->w, (float)g->h);
        ohb_display_draw(&d, canvas), ui_sdl_end(), SDL_RenderPresent(p->over);
    }
    SDL_DestroySurface(s);
    return ok;
}
static void frame_now(App *a, Sheet *p, int step) {
    if (p->frames && step % 2 == 0 && still(a, p)) SDL_WriteIO(p->frames, p->page->pixels, (size_t)p->page->pitch * (size_t)p->page->h);
}
int app_without_window(App *a) {
    const Args *g = &a->args;
    Sheet page = { NULL, NULL, g->frames ? SDL_IOFromFile(g->frames, "wb") : NULL };
    static const uint8_t turns[OHB_TURN_KEYS] = { OHB_LEFT, OHB_RIGHT, OHB_NOSE_DOWN, OHB_NOSE_UP, OHB_ROLL_LEFT, OHB_ROLL_RIGHT };
    if (g->film) return film_alone(a);
    if (!app_take_off(a, g->level ? g->level : a->host.campaign.level[0].level, NULL, NULL, 0)) return 1;
    ohb_audio_level(a->audio, a->now->world);
    OhbControls c = { { 0 }, 0, 0, 0, 0, 0, a->input.level, 1 };
    uint64_t was = 0;
    const char *said = NULL;
    int n = 0;
    if (g->scene) {
        int on = ohb_cinema_begin(&a->cinema, a->now, (OhbCinemaKind)g->scene);
        for (; on && (float)n < g->run * STEPS; n++) {
            on = ohb_cinema_step(&a->cinema, a->now, STEP);
            if (g->scene == OHB_LEAVES) ohb_audio_step(a->audio, a->now); else ohb_audio_write(a->audio);
            frame_now(a, &page, n);
        }
        SDL_Log("scene: %s after %.2f seconds", on ? "still on" : "over", (double)n / STEPS);
    } else for (; (float)n < g->run * STEPS; n++) {
        uint64_t held = 0;
        for (int i = 0; i < g->holds; i++) if ((float)n / STEPS >= g->hold[i].from && (float)n / STEPS < g->hold[i].to) held |= (uint64_t)1 << g->hold[i].control;
        for (int i = 0; i < OHB_TURN_KEYS; i++) c.held[i] = ohb_key_way(c.held[i], (int)(held >> turns[i] & 1), STEP);
        c.faster = (int)(held >> OHB_FASTER & 1), c.slower = (int)(held >> OHB_SLOWER & 1);
        const OhbTriggers t = app_triggers(held, held & ~was, 0);
        was = held, a->now->look = app_looks(held);
        const OhbEnd end = app_step(a, &c, &t);
        frame_now(a, &page, n);
        if (ohb_audio_words(a->audio) != said && (said = ohb_audio_words(a->audio))) SDL_Log("step %d: E.V.E.: %s", n, said);
        if (end == OHB_FLIES_ON) continue;
        SDL_Log("step %d: %s", n, end == OHB_HAS_WON ? "won" : end == OHB_HAS_EJECTED ? "ejected" : end == OHB_HAS_FAILED ? "failed" : "lost");
        break;
    }
    if (n) say_where(a->now, n);
    int ok = 1;
    if (g->shot) {
        ohb_draw_settle(a->draw);
        const Uint64 t = SDL_GetTicksNS();
        ok = still(a, &page) && SDL_SavePNG(page.page, g->shot);
        SDL_Log(ok ? "picture: %.1f ms" : "no picture", (double)(SDL_GetTicksNS() - t) / 1e6);
    }
    if (page.frames) SDL_CloseIO(page.frames);
    if (page.over) ui_sdl_close(), SDL_DestroyRenderer(page.over);
    SDL_DestroySurface(page.page);
    return !ok;
}
