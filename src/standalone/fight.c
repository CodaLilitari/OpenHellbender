/* fight.c - see app.h: a fight with others (party.h), from this machine's side */
#include "app.h"
#include "map.h"

#include <math.h>
#include <string.h>

static int me(const App *a) { return a->party.session.me; }
static int together(const App *a) { return a->now->several.rules.sides == OHB_TOGETHER; }
static const OhbBattle *battle(const App *a) { return &a->now->scene->battle; }

/* ---- whom the arrow points to ------------------------------------------- */
static int may_be_tracked(const App *a, int i) { return i >= 0 && i < OHB_PILOTS && i != me(a) && ohb_flies(battle(a), i) && !battle(a)->pilot[i].hidden; }
int app_tracked(const App *a) {
    if (may_be_tracked(a, a->tracks)) return a->tracks;
    return me(a) >= 0 ? ohb_nearest(battle(a), a->now->several.ship[me(a)].at, me(a)) : -1;
}
/* The next of them, and after the last whoever is nearest, as at first. */
static void track_next(App *a, int by) {
    int i = a->tracks;
    do i += by; while (i >= 0 && i < OHB_PILOTS && !may_be_tracked(a, i));
    if (i < -1) for (i = OHB_PILOTS - 1; i >= 0 && !may_be_tracked(a, i);) i--;
    a->tracks = i >= OHB_PILOTS ? -1 : i;
    ohb_audio_play(a->audio, "text-2.wav", 0);
}

/* ---- its beginning and its end ------------------------------------------ */
static void heard(void *who, const OhbFlight *f, int again) {
    App *a = (App *)who;
    if (again) ohb_audio_again(a->audio, f, again); else ohb_audio_step(a->audio, f);
}
void app_hears(App *a) { a->party.hears = a, a->party.flown = heard; }
void app_fight_options(App *a) {
    const Args *g = &a->args;
    OhbLobby *l = &a->host.lobby;
    if (g->name) SDL_strlcpy(l->name, g->name, sizeof l->name);
    if (g->teams) l->sides = OHB_BY_TEAMS;
    if (g->together) l->sides = OHB_TOGETHER;
    if (g->level && (g->host || g->serve)) ohb_lobby_level(l, g->level);
    if (g->difficulty >= 0) l->difficulty = g->difficulty;
    if (g->host || g->serve) SDL_strlcpy(l->game, g->host ? g->host : g->serve, sizeof l->game);
    if (g->looks) l->looks = g->looks;
    if (g->internet) l->internet = 1;
    if (g->port) l->port = g->port;
    if (g->bots >= 0) l->bots = g->bots;
    if (g->skill >= 0) l->skill = g->skill;
    if (g->kills >= 0) l->kills = g->kills;
    if (g->minutes >= 0) l->minutes = g->minutes;
    ohb_lobby_check(l);
}
void app_fight_opens(App *a) { if (a->args.join) ohb_lobby_goes(&a->host.lobby, a->args.join); else ohb_lobby_opens(&a->host.lobby); }
int app_fight_begins(App *a) { return app_fight_opens(a), a->party.on && (a->args.join || ohb_session_start(&a->party.session)); }
static void begins(App *a) {
    app_land(a);
    a->party.fresh = 0, a->now = ohb_party_flight(&a->party), a->tracks = -1, a->scores = a->tells = 0, a->host.lobby.gives_up = 0;
    SDL_zeroa(a->tag);
    ohb_bot_begin(&a->hand, 1996, a->host.lobby.skill);
    ohb_ways_end(a->ways), a->ways = a->args.autopilot ? ohb_ways_new() : NULL;
    if (!app_lay_out(a)) { SDL_Log("%s: %s", a->party.session.set.level, SDL_GetError()), ohb_party_leave(&a->party); return; }
    ohb_audio_level(a->audio, a->now->world);
}
static void ends(App *a) { a->talks = 0, app_land(a); }

/* ---- a step ------------------------------------------------------------- */
static OhbAsk asks(App *a, uint64_t *asked, const OhbCapture *run) {
    OhbControls c = { .level = a->input.level, .boost = 1 };
    OhbTriggers t = { 0 };
    if (a->args.autopilot && ohb_party_fights(&a->party) && me(a) >= 0) return ohb_bot_asks(&a->hand, a->ways, a->now, me(a), -1);
    if (run) t = app_held(a, &c, (float)run->steps / STEPS);
    else if (!a->away && !a->talks && !ohb_menu_is_open(&a->menu)) t = app_hands(a, &c, asked);
    app_eve(a, &c, &t);
    if (!together(a)) t.next_goal = t.previous_goal = t.beacon = 0;
    OhbAsk ask = ohb_ask(&c, &t);
    if (a->host.lobby.gives_up) ask.does |= OHB_ASKS_ANOTHER, a->host.lobby.gives_up = 0;
    return ask;
}
int app_with_others(App *a, OhbCapture *run) {
    OhbParty *p = &a->party;
    uint64_t asked = 0;
    ohb_lobby_tends(&a->host.lobby);
    const int due = p->on ? ohb_party_hears(p) : 0;
    if (ohb_party_fights(p) && (p->fresh || a->now == &a->flight)) begins(a);
    /* A late join starts with the host's history. Neither those steps nor
     * prediction replays consume --run, --hold or a frame of our recording.
     * One poll may advance several steps, or none while waiting for the host. */
    for (int i = 0; i < due && ohb_party_fights(p); i++) {
        const uint32_t before = p->session.step;
        ohb_party_flies(p, asks(a, &asked, run));
        if (run && p->session.step != before) {
            if (!app_frame_now(a, run, (int)run->steps)) return 0;
            if (++run->steps >= run->target) break;
        }
    }
    ohb_party_tells(p);
    if (!ohb_party_fights(p)) { if (a->now != &a->flight) ends(a); return 1; }   /* he has left it, too: its worlds are gone by then */
    #define ASKED(control) (asked >> (control) & 1)
    if (ASKED(OHB_NEXT_OBJECTIVE) && !together(a)) track_next(a, SDL_GetModState() & SDL_KMOD_SHIFT ? -1 : 1);
    if (ASKED(OHB_NAV_COMPUTER)) a->scores = a->tells = !a->scores, ohb_audio_play(a->audio, a->scores ? "scrn2u.wav" : "scrn2d.wav", 0);
    if (together(a) && a->goal != battle(a)->now && !a->now->several.over) a->goal = battle(a)->now, app_tell(a);
    for (int i = OHB_TAUNT_1; i <= OHB_TAUNT_7; i++) if (ASKED(i)) ohb_session_taunts(&p->session, 1 + i - OHB_TAUNT_1);
    if (ASKED(OHB_TALK)) app_talk(a);
    app_switches(a, asked);
    return 1;
}

/* ---- a line to the others ------------------------------------------------ */
void app_talk(App *a) { if (a->party.on && me(a) >= 0) a->talks = 1, a->says[0] = 0; }
/* 1: it was for the line. */
int app_talk_event(App *a, const SDL_Event *e) {
    const size_t n = strlen(a->says);
    if (!a->talks) return 0;
    if (e->type == SDL_EVENT_TEXT_INPUT) { if (n + strlen(e->text.text) < sizeof a->says) SDL_strlcat(a->says, e->text.text, sizeof a->says); return 1; }
    if (e->type != SDL_EVENT_KEY_DOWN) return 0;
    switch (e->key.scancode) {
    case SDL_SCANCODE_ESCAPE: a->talks = 0; break;
    case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER:
        a->talks = 0;
        if (n) ohb_session_says(&a->party.session, a->says);
        break;
    case SDL_SCANCODE_BACKSPACE: {
        size_t k = n;
        while (k > 1 && ((unsigned char)a->says[k - 1] & 0xC0) == 0x80) k--;
        if (k) a->says[k - 1] = 0;
        break;
    }
    default: break;
    }
    return 1;
}

/* ---- what is read of it ------------------------------------------------- */
/* Whether nothing stands between them: in parts, since a way goes no farther than a cell at once. */
static int in_the_open(const App *a, const int32_t from[3], const int32_t to[3]) {
    const OhbSolids all = ohb_scene_solids(a->now->scene);
    int32_t at[3], next[3];
    float way[3], far = 0;
    for (int i = 0; i < 3; i++) way[i] = (float)(i == 1 ? to[i] - from[i] : (int32_t)(((uint32_t)to[i] - (uint32_t)from[i]) << 6) >> 6), far += way[i] * way[i];
    const int parts = (int)(sqrtf(far) / 65536.0f / 6.0f) + 1;
    memcpy(at, from, sizeof at);
    for (int k = 1; k <= parts && parts < 80; k++) {
        OhbHit hit = { .when = 0x10000 };
        for (int i = 0; i < 3; i++) next[i] = from[i] + (int32_t)(way[i] * (float)k / (float)parts);
        ohb_trace(&all, at, next, OHB_SOLID_ALL, &hit);
        if (hit.hit) return 0;
        memcpy(at, next, sizeof at);
    }
    return parts < 80;
}
static void names(App *a, OhbOthers *o, const OhbCamera *c, float width, float height) {
    const OhbBattle *b = battle(a);
    const int own = SDL_max(me(a), 0), teams = a->now->several.rules.sides == OHB_BY_TEAMS;
    for (int i = 0; i < OHB_PILOTS; i++) {
        const OhbPilot *p = &b->pilot[i];
        const int mate = i != me(a) && p->here && ((teams && p->team == b->pilot[own].team) || together(a));
        const int32_t over[3] = { a->ship[i].at[0], a->ship[i].at[1] + p->size, a->ship[i].at[2] };
        float at[2], scale;
        const int there = i != me(a) && ohb_flies(b, i) && app_in_picture(c, over, width, height, at, &scale) && (mate || (!p->hidden && in_the_open(a, c->from.at, a->ship[i].at)));
        a->tag[i] = a->window ? SDL_clamp(a->tag[i] + (there ? 0.12f : -0.12f), 0.0f, 1.0f) : 1.0f;
        if (!there || a->tag[i] <= 0) continue;
        o->tag[o->tags++] = (OhbTag){ a->party.session.seat[i].name, p->team, mate, { at[0], at[1] }, a->tag[i] };
    }
}
static void list(const App *a, OhbOthers *o) {
    const OhbSession *s = &a->party.session;
    int order[OHB_PILOTS], n = 0;
    for (int i = 0; i < OHB_PILOTS; i++) {
        if (!battle(a)->pilot[i].here) continue;
        int k = n++;
        for (; k > 0 && ohb_match_ahead(a->now, i, order[k - 1]); k--) order[k] = order[k - 1];
        order[k] = i;
    }
    for (int k = 0; k < n; k++) {
        const int i = order[k];
        const OhbPilot *p = &battle(a)->pilot[i];
        o->rank[o->ranks++] = (OhbRank){ s->seat[i].name, ohb_ship_name(p->here), p->team, p->kills, p->deaths, p->kills * 2 - p->deaths,
                                         s->seat[i].of == OHB_SEAT_BOT ? -2 : i == me(a) && !s->hosts ? 1 + (int)(s->line[0].ping / 1000) : s->seat[i].ping, i == me(a), p->arms.hull <= 0 };
        if (p->team >= 0 && p->team < OHB_TEAMS) o->sum[p->team] += p->kills * 2 - p->deaths;
    }
}
OhbOthers app_read_others(App *a, OhbDisplay *d, const OhbCamera *c, float width, float height) {
    static char under[160], rules[128], title[64], trouble[64];
    const OhbParty *p = &a->party;
    const OhbSeveral *m = &a->now->several;
    const OhbArms *arms = &battle(a)->arms;
    const Uint64 now = SDL_GetTicks();
    OhbOthers o = { .now = (double)now / 1000.0, .typing = a->talks ? a->says : NULL, .cockpit = d->cockpit, .by_teams = m->rules.sides == OHB_BY_TEAMS, .together = together(a), .rules = rules,
                    .time_left = m->rules.seconds && !m->over ? SDL_max(m->rules.seconds - m->time / 65536, 0) : -1 };
    names(a, &o, c, width, height);
    list(a, &o);
    for (int i = 0; i < p->lines; i++) {
        const float seen = SDL_clamp(9.0f - (float)(now - p->line[i].when) / 1000.0f, 0.0f, 1.0f);
        o.news[o.newses++] = (OhbNews){ p->line[i].text, (int)p->line[i].of, a->talks ? 1.0f : seen };
    }
    /* Whom the arrow points to, and whom his missiles go for. In a mission it is what they are after, as for one alone. */
    const int who = together(a) ? -1 : app_tracked(a);
    if (!together(a) || m->over) d->goal = NULL, d->target = NULL, d->goal_time = -1, d->goal_text = NULL, d->goal_in_view = 0;
    if (who >= 0 && me(a) >= 0) {
        const OhbShip *own = &a->now->ship, *his = &m->ship[who];
        const float x = (float)((int32_t)(((uint32_t)his->at[0] - (uint32_t)own->at[0]) << 6) >> 6), z = (float)((int32_t)(((uint32_t)his->at[2] - (uint32_t)own->at[2]) << 6) >> 6), y = (float)(his->at[1] - own->at[1]);
        const float way = atan2f(x, z) - (float)(int16_t)own->angle[2] * 9.587379924e-05f;
        d->goal = p->session.seat[who].name, d->goal_far = (int)(sqrtf(x * x + y * y + z * z) / 65536.0f), d->goal_way = way;
    }
    if (arms->target >= OHB_RIVAL && arms->target < OHB_RIVAL + OHB_PILOTS) {
        const int i = arms->target - OHB_RIVAL;
        float scale;
        app_in_picture(c, a->ship[i].at, width, height, d->locked, &scale), d->locked[2] = (float)battle(a)->pilot[i].size / 65536.0f * 0.8f * scale;
    }
    /* The list: while he likes to see it, while he has no ship, and when the fight is over. */
    char kills[24] = "", minutes[24] = "";
    if (m->rules.kills) SDL_snprintf(kills, sizeof kills, ", to %d", m->rules.kills);
    if (m->rules.seconds) SDL_snprintf(minutes, sizeof minutes, ", %d minutes", m->rules.seconds / 60);
    if (together(a)) SDL_snprintf(rules, sizeof rules, "%s, together: %s", ohb_lobby_place(&a->host.lobby, p->session.set.level), ohb_difficulty_name(m->rules.difficulty));
    else SDL_snprintf(rules, sizeof rules, "%s: %s%s%s", ohb_arena_name(p->session.set.level), m->rules.sides == OHB_BY_TEAMS ? "team against team" : "each against all", kills, minutes);
    SDL_strlcpy(title, p->session.set.name, sizeof title), under[0] = 0;
    const int lost = me(a) >= 0 && arms->hull <= 0;
    if (m->over && together(a)) {
        const int won = !battle(a)->failed, left = SDL_max(OHB_LOBBY_NEXT - m->over / 65536, 0);
        const char *next = ohb_lobby_next(&a->host.lobby, p->session.set.level, won);
        SDL_strlcpy(title, won ? next ? "Mission accomplished" : "The campaign is won" : "The mission has failed", sizeof title);
        if (won && next) SDL_snprintf(under, sizeof under, "Next: %s, in %d.", ohb_lobby_place(&a->host.lobby, next), left);
        else SDL_snprintf(under, sizeof under, won ? "Back to where all of you have met in %d." : "It begins once more in %d.", left);
    } else if (m->over) {
        const OhbRank *first = o.ranks ? &o.rank[0] : NULL;
        if (first) SDL_snprintf(title, sizeof title, first->me && !o.by_teams ? "You have won" : "%s has won", o.by_teams ? ohb_team_name[first->team & 3] : first->name);
        SDL_snprintf(under, sizeof under, "The next fight begins in %d.", SDL_max(12 - m->over / 65536, 0));
    } else if (lost) {
        const int gone = battle(a)->player.gone;
        SDL_strlcpy(title, p->killer[0] ? p->killer : "Your ship is lost", sizeof title);
        SDL_snprintf(under, sizeof under, together(a) ? "Another ship in %d, as long as one of you flies." : gone > 0x18000 ? "Fire for another ship, or wait %d more." : "Another ship in %d.", SDL_max(5 - gone / 65536, 0));
    }
    o.title = title, o.under = under, o.shown = a->scores || lost || m->over;
    const int32_t ms = ohb_session_trouble(&p->session);
    if (ms > 1000) SDL_snprintf(trouble, sizeof trouble, "Nothing from the host for %d seconds", ms / 1000), o.trouble = trouble;
    return o;
}
