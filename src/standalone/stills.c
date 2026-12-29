/* stills.c - see app.h: without a window, a flight by the options, and a picture */
#include "app.h"
#include "replace.h"
#include "ui_sdl.h"

#include <string.h>

static void say_where(const OhbFlight *f, int steps) {
    const OhbShip *s = &f->ship;
    SDL_Log("step %d: at %.3f %.3f %.3f, pitch %.1f bank %.1f heading %.1f, %.2f units a second", steps,
            s->at[0] / 65536.0, s->at[1] / 65536.0, s->at[2] / 65536.0, s->angle[0] * 360.0 / 65536, s->angle[1] * 360.0 / 65536,
            s->angle[2] * 360.0 / 65536, s->speed[2] / 65536.0);
}
static int picture_file(SDL_Surface *s, const char *path) {
    OhbReplacement to;
    SDL_IOStream *file = ohb_replace_begin(&to, path);
    return file && ohb_replace_end(&to, SDL_SavePNG_IO(s, file, false));
}
/* One of its pictures, as the film has it but for its size, and what is heard of it till then, or of all of it. */
static int film_alone(App *a) {
    const Args *g = &a->args;
    SDL_Surface *s = SDL_CreateSurface(g->w, g->h, SDL_PIXELFORMAT_XRGB8888);
    SDL_Renderer *r = s ? SDL_CreateSoftwareRenderer(s) : NULL;
    int n = 0;
    while (r && ohb_films_step(&a->films, n ? 1.0 / STEPS : 0)) {
        if ((g->run > 0.0f && n >= g->run * STEPS) || (g->shot && !g->wav && g->run <= 0.0f)) break;
        ohb_audio_write(a->audio);
        n++;
    }
    SDL_Log("%s: %.2f seconds", g->film, (double)n / STEPS);
    int ok = r && a->films.seen && !a->films.failed;
    if (ok && g->shot) {
        ok = SDL_RenderClear(r) && ohb_films_draw(&a->films, r, g->w, g->h) &&
             SDL_RenderPresent(r) && picture_file(s, g->shot);
    }
    ohb_films_end(&a->films), SDL_DestroyRenderer(r), SDL_DestroySurface(s);
    return !ok;
}
/* What there is to see now, with the display if that was asked for. */
int app_still(App *a, OhbCapture *p) {
    const Args *g = &a->args;
    if (!p->page && (p->page = SDL_CreateSurface(g->w, g->h, SDL_PIXELFORMAT_ARGB8888)) && g->display) p->over = SDL_CreateSoftwareRenderer(p->page);
    SDL_Surface *s = p->page && app_picture(a, 1.0f, g->w, g->h) ? ohb_draw_read(a->draw) : NULL;
    const int ok = s && SDL_SetSurfaceBlendMode(s, SDL_BLENDMODE_NONE) && SDL_SetSurfaceClipRect(p->page, NULL) /* the display's last one */ &&
                   SDL_BlitSurface(s, NULL, p->page, NULL);
    const OhbCanvas *canvas = ok && p->over && !a->cinema.kind ? ui_sdl_begin(p->over, g->w, g->h) : NULL;
    if (canvas) app_readings(a, canvas, 1.0f), ui_sdl_end(), SDL_RenderPresent(p->over);
    SDL_DestroySurface(s);
    return ok;
}
int app_frame_now(App *a, OhbCapture *p, int step) {
    if (!p->frames || step % 2) return 1;
    if (!app_still(a, p)) return 0;
    const size_t bytes = (size_t)p->page->pitch * (size_t)p->page->h;
    return SDL_WriteIO(p->frames, p->page->pixels, bytes) == bytes;
}
/* A fight with others, or missions, for so long. Where somebody can come in, by everybody's clock; else as fast as it goes. */
static int fight(App *a, OhbCapture *page) {
    const Args *g = &a->args;
    OhbParty *p = &a->party;
    Uint64 fought = SDL_GetTicks();                      /* the last time that there was one */
    uint32_t is = 0;                                     /* which fight it is */
    uint32_t reported = 0;
    int lines = 0;
    p->time = g->host && !g->port ? 1 : 0;
    if (!app_fight_begins(a)) { SDL_Log("%s", p->why); return 0; }
    /* Even a single --shot needs a world and its first step. */
    page->target = SDL_max(1u, (uint32_t)SDL_ceilf(g->run * STEPS));
    while (page->steps < page->target) {
        if (p->time) p->time += 1000000 / STEPS + 1; else SDL_DelayNS(2000000);
        if (!app_with_others(a, page)) return 0;
        if (ohb_party_fights(p)) fought = SDL_GetTicks();
        if (!p->on || SDL_GetTicks() - fought > 30000) { SDL_Log("over: %s", p->why); return 0; }
        for (; lines < (int)p->said; lines++) if ((int)p->said - lines <= p->lines) SDL_Log("%s", p->line[p->lines - ((int)p->said - lines)].text);
        if (!ohb_party_fights(p)) continue;
        if (p->session.fight != is) is = p->session.fight, SDL_Log("%s", ohb_lobby_place(&a->host.lobby, p->session.set.level));
        /* In a private run nobody can start another campaign from
         * the lobby. Finish on the last victory while the flight is
         * still here for the picture and the final sums. */
        if (p->time && is != reported && p->session.set.sides == OHB_TOGETHER && a->now->several.over) {
            const int won = !a->now->scene->battle.failed;
            const char *level = p->session.set.level;
            reported = is;
            SDL_Log("%s %s at step %u (total %u)", level, won ? "won" : "failed", a->now->several.steps, page->steps);
            if (won && !ohb_lobby_next(&a->host.lobby, level, won)) break;
        }
    }
    for (int i = 0; i < OHB_PILOTS; i++) if (a->now->scene->pilot[i].here)
        SDL_Log("%s: %d destroyed, %d lost, hull %.2f, at %.1f %.1f %.1f", p->session.seat[i].name, a->now->scene->pilot[i].kills, a->now->scene->pilot[i].deaths, a->now->scene->pilot[i].arms.hull / 65536.0,
                a->now->several.ship[i].at[0] / 65536.0, a->now->several.ship[i].at[1] / 65536.0, a->now->several.ship[i].at[2] / 65536.0);
    const OhbSession *s = &p->session;
    if (!s->hosts) SDL_Log("ping %d ms, %d steps ahead, %u flown again of %u, sum %08x of step %u, %u times not the same", (int)(s->line[0].ping / 1000), (int)(s->step - 1 - s->settled), s->redone, s->settled,
                           s->sum[s->settled / STEPS % 8], s->sum_of[s->settled / STEPS % 8], s->lost_steps);
    else SDL_Log("sum %08x of step %u", s->sum[s->settled / STEPS % 8], s->sum_of[s->settled / STEPS % 8]);
    return 1;
}
int app_without_window(App *a) {
    const Args *g = &a->args;
    if (g->film) return film_alone(a);
    OhbReplacement frames;
    OhbCapture page = { .frames = g->frames ? ohb_replace_begin(&frames, g->frames) : NULL };
    if (g->frames && !page.frames) { SDL_Log("Cannot open frame output: %s", SDL_GetError()); return 1; }
    int ok = 0;
    const int others = g->host || g->join;
    if (others ? !fight(a, &page) : g->load ? app_load_file(a, g->load) < APP_FLIES_ON : !app_take_off(a, g->level ? g->level : a->host.campaign.level[0].level, NULL, NULL, 0)) goto done;
    if (!others) ohb_audio_level(a->audio, a->now->world);
    OhbControls c = { { 0 }, 0, 0, 0, 0, 0, a->input.level, 1 };
    const char *said = NULL;
    int n = 0;
    if (others) {}
    else if (g->scene) {
        int on = ohb_cinema_begin(&a->cinema, a->now, (OhbCinemaKind)g->scene);
        for (; on && (float)n < g->run * STEPS; n++) {
            on = ohb_cinema_step(&a->cinema, a->now, STEP);
            if (g->scene == OHB_LEAVES) ohb_audio_step(a->audio, a->now); else ohb_audio_write(a->audio);
            if (!app_frame_now(a, &page, n)) goto done;
        }
        SDL_Log("scene: %s after %.2f seconds", on ? "still on" : "over", (double)n / STEPS);
    } else for (; (float)n < g->run * STEPS; n++) {
        const OhbTriggers t = app_held(a, &c, (float)n / STEPS);
        const OhbEnd end = app_step(a, &c, &t);
        if (!app_frame_now(a, &page, n)) goto done;
        if (ohb_audio_words(a->audio) != said && (said = ohb_audio_words(a->audio))) SDL_Log("step %d: E.V.E.: %s", n, said);
        if (end == OHB_FLIES_ON) continue;
        SDL_Log("step %d: %s", n, end == OHB_HAS_WON ? "won" : end == OHB_HAS_EJECTED ? "ejected" : end == OHB_HAS_FAILED ? "failed" : "lost");
        break;
    }
    if (n) say_where(a->now, n);
    ok = 1;
    if (g->shot) {
        ohb_draw_settle(a->draw);
        const Uint64 t = SDL_GetTicksNS();
        ok = app_still(a, &page) && picture_file(page.page, g->shot);
        SDL_Log(ok ? "picture: %.1f ms" : "no picture", (double)(SDL_GetTicksNS() - t) / 1e6);
    }
done:
    if (page.frames && !ohb_replace_end(&frames, ok)) {
        SDL_Log("Could not finish frame output");
        ok = 0;
    }
    if (page.over) ui_sdl_close(), SDL_DestroyRenderer(page.over);
    SDL_DestroySurface(page.page);
    return !ok;
}
