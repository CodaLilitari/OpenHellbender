/* server.c - see app.h: a game that is open to others, without a window, a graphics card or a ship of its own */
#include "app.h"

static int players(const OhbSession *s) {
    int n = 0;
    for (int i = 0; i < OHB_PILOTS; i++) n += s->seat[i].of == OHB_SEAT_PLAYER;
    return n;
}
int app_serve(App *a) {
    OhbParty *p = &a->party;
    OhbSession *s = &p->session;
    const Uint64 until = a->args.run > 0 ? SDL_GetTicks() + (Uint64)(a->args.run * 1000) : 0;
    uint32_t said = 0, fight = 0;
    OhbLobby *l = &a->host.lobby;
    OhbRouterSays told = OHB_ROUTER_ASKED;
    char at[64];
    p->flown = NULL, l->watches = 1;
    app_fight_opens(a);
    if (!p->on) { SDL_Log("%s", p->why); return 1; }
    SDL_Log("%s: %s is open at UDP port %d", s->set.name, ohb_lobby_place(l, s->set.level), l->port);
    for (int i = 0; ohb_udp_mine(i, at, sizeof at); i++) SDL_Log("%s", at);
    while (!a->quit && p->on && (!until || SDL_GetTicks() < until)) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) a->quit |= e.type == SDL_EVENT_QUIT;   /* Ctrl+C too */
        ohb_lobby_tends(l);
        if (l->router && l->router_says != told) {
            told = l->router_says;
            SDL_Log(told == OHB_ROUTER_OPEN ? "From the internet: %s" : told == OHB_ROUTER_BEHIND ? "The router is behind another one: nobody can come in from the internet%s" : "The router lets nobody in by itself%s",
                    told != OHB_ROUTER_OPEN ? "" : l->way_in[0] ? l->way_in : "yes, but the router has not said by which address");
        }
        for (int due = ohb_party_hears(p); due > 0; due--) ohb_party_flies(p, (OhbAsk){ 0 });
        /* It rests while nobody is there, and begins anew for the first who comes. */
        const int there = players(s);
        if (there && s->phase == OHB_LOBBY && !ohb_session_start(s)) { SDL_Log("%s is not in these game files", s->set.level); return 1; }
        if (!there && s->phase == OHB_FIGHTS) ohb_session_stop(s);
        if (s->phase == OHB_FIGHTS && s->fight != fight) fight = s->fight, SDL_Log("%s", ohb_lobby_place(l, s->set.level));
        ohb_party_tells(p);
        for (; said != p->said; said++) if (p->said - said <= (uint32_t)p->lines) SDL_Log("%s", p->line[p->lines - (int)(p->said - said)].text);
        SDL_DelayNS(there ? 2000000 : 30000000);
    }
    return 0;
}
