/* party.c - see party.h */
#include <SDL3/SDL.h>
#include "party.h"

#include <stdlib.h>

static int64_t now_us(const OhbParty *p) { return p->time ? p->time : (int64_t)(SDL_GetTicksNS() / 1000); }

const char *ohb_ship_name(int looks) {
    static const char *const names[] = { "Hellbender", "War Hammer", "Nemesis", "Sun Fire", "Sand Tiger", "Behemoth", "Silver Hornet", "Deathbringer", "Bounder" };
    return looks >= 1 && looks <= OHB_LOOKS ? names[looks - 1] : "";
}

const char *ohb_arena_name(const char *level) {          /* the original's (0x504D98 and on) */
    static const char *const names[] = { "Box Forest", "Close Quarters", "Pariah" };
    return !SDL_strncasecmp(level, "NETLVL", 6) && level[6] >= '1' && level[6] <= '3' && !level[7] ? names[level[6] - '1'] : level;
}
const char *ohb_difficulty_name(int difficulty) {
    static const char *const names[] = { "Easy", "Normal", "Hard", "Hellbent" };
    return names[SDL_clamp(difficulty, 0, 3)];
}
const char *ohb_taunt(int number) {
    static const char *const says[] = { "Catch me if you can.", "Nice shot!", "That was close.", "Look behind you.", "Sorry about that.", "Is that all you have?", "Good fight." };
    return says[SDL_clamp(number, 1, 7) - 1];
}

/* ---- what is to be read */
static void says(OhbParty *p, OhbLineOf of, const char *fmt, ...) {
    if (p->lines == OHB_PARTY_LINES) SDL_memmove(p->line, p->line + 1, sizeof *p->line * --p->lines);
    OhbPartyLine *l = &p->line[p->lines++];
    va_list all;
    va_start(all, fmt), SDL_vsnprintf(l->text, sizeof l->text, fmt, all), va_end(all);
    l->of = of, l->when = SDL_GetTicks(), p->said++;
}
static void told(void *ctx, OhbTold what, int who, int number, const char *text) {
    OhbParty *p = (OhbParty *)ctx;
    const OhbSession *s = &p->session;
    const int together = s->rules.sides == OHB_TOGETHER;
    for (int i = 0; i < OHB_PILOTS; i++) if (s->seat[i].of != OHB_SEAT_FREE) SDL_strlcpy(p->known[i], s->seat[i].name, sizeof p->known[i]);
    const char *name = who >= 0 && who < OHB_PILOTS ? p->known[who] : "", *by = number >= 0 && number < OHB_PILOTS ? p->known[number] : "";
    switch (what) {
    case OHB_TOLD_LINE: says(p, OHB_LINE_SAID, "%s: %s", name, text); break;
    case OHB_TOLD_TAUNT: says(p, OHB_LINE_SAID, "%s: %s", name, ohb_taunt(number)); break;
    case OHB_TOLD_COMES: says(p, OHB_LINE_NEWS, "%s is here", text); break;
    case OHB_TOLD_GOES: says(p, OHB_LINE_NEWS, "%s has gone", text); break;
    case OHB_TOLD_LOST:
        if (who == s->me) {
            SDL_snprintf(p->killer, sizeof p->killer, together && number < 0 ? "Your ship is lost" : number == who || number < 0 ? "You destroyed yourself" : "Killed by %s", by);
            says(p, OHB_LINE_MINE, "%s", p->killer);
        } else if (number == who || number < 0) says(p, OHB_LINE_NEWS, together && number < 0 ? "%s has lost a ship" : "%s has crashed", name);
        else if (number == s->me) says(p, OHB_LINE_MINE, "You killed %s", name);
        else says(p, OHB_LINE_NEWS, "%s killed %s", by, name);
        break;
    }
}

/* ---- what the session asks for */
static void sends(void *ctx, const OhbAddress *to, const uint8_t *bytes, int size) { ohb_udp_send(((OhbParty *)ctx)->udp, to, bytes, size); }
static void land(OhbParty *p) {
    for (int i = 0; i < p->worlds; i++) ohb_scene_end(&p->scene[i]), ohb_world_free(&p->world[i]);
    p->worlds = 0;
}
static int begins(void *ctx, const char *level, const OhbRules *rules, OhbFlight *flight[2]) {
    OhbParty *p = (OhbParty *)ctx;
    const char *missing = "";
    land(p), p->fresh = 1, p->killer[0] = 0;
    for (int i = 0; i < 2 && flight[i]; i++) {
        p->worlds++;
        if (!ohb_world_load(&p->world[i], p->game, p->startup, level, &missing)) { SDL_Log("%s: no .%s", level, missing); return 0; }
        if (!ohb_match_begin(flight[i], &p->world[i], &p->scene[i], rules)) return 0;
    }
    return 1;
}
static void flown(void *ctx, const OhbFlight *f, uint32_t step, int again) {
    OhbParty *p = (OhbParty *)ctx;
    (void)step;
    if (p->flown) p->flown(p->hears, f, again);
}
static OhbSessionHost wants(OhbParty *p) { return (OhbSessionHost){ p, sends, begins, flown, told }; }

/* ---- a name, looked up by somebody else, since that may take its time */
typedef struct OhbFinder { char name[128]; OhbAddress at[8]; int n; SDL_AtomicInt done; SDL_Thread *thread; } Finder;
static int SDLCALL finds(void *who) {
    Finder *f = (Finder *)who;
    f->n = ohb_udp_find(f->name, OHB_PORT, f->at, 8);
    if (SDL_AddAtomicInt(&f->done, 1) == 1) SDL_free(f);   /* nobody waits for it any more */
    return 0;
}
static void forget_finder(OhbParty *p) {                 /* it cannot be stopped: whoever of the two is later puts it away */
    Finder *f = p->finder;
    p->finder = NULL;
    if (f && SDL_AddAtomicInt(&f->done, 1) == 1) SDL_free(f);
}

/* ---- one begins, and is over */
void ohb_party_begin(OhbParty *p, const OhbPod *game, const OhbPod *startup) {
    memset(p, 0, sizeof *p);
    p->game = game, p->startup = startup, p->me = (OhbSeat){ .of = OHB_SEAT_PLAYER, .name = "Pilot", .looks = 1 };
}
static void over(OhbParty *p, const char *why) {
    if (p->on && p->session.phase) ohb_session_end(&p->session, "");
    forget_finder(p), ohb_udp_close(p->udp), p->udp = NULL, land(p);
    p->on = 0, p->tos = p->trying = 0;
    SDL_strlcpy(p->why, why, sizeof p->why);
}
void ohb_party_leave(OhbParty *p) { over(p, ""); }
void ohb_party_end(OhbParty *p) { over(p, ""), ohb_party_looks_away(p); }

int ohb_party_host(OhbParty *p, const OhbSetUp *set, int port) {
    char why[128];
    over(p, "");
    if (!p->time && !(p->udp = ohb_udp_open(port, 0))) {   /* by a clock of its own nobody can come in, and the fight is the same each time */
        SDL_snprintf(why, sizeof why, "%s. Is another game open here?", SDL_GetError()), over(p, why);
        return 0;
    }
    const OhbSessionHost h = wants(p);
    ohb_session_host(&p->session, &h, set, &p->me, p->time ? 1996 : ohb_udp_chance(), now_us(p));
    p->on = 1, p->lines = 0;
    return 1;
}
static void knocks(OhbParty *p) {
    const OhbSessionHost h = wants(p);
    ohb_session_join(&p->session, &h, &p->to[p->trying], &p->me, ohb_udp_chance(), now_us(p));
    p->tried = SDL_GetTicks();
}
void ohb_party_join(OhbParty *p, const char *where) {
    over(p, "");
    memset(&p->session, 0, sizeof p->session), p->session.me = -1;   /* OHB_KNOCKS */
    if (!(p->udp = ohb_udp_open(OHB_PORT, 1))) { over(p, SDL_GetError()); return; }
    p->on = 1, p->lines = 0;
    Finder *f = p->finder = (Finder *)SDL_calloc(1, sizeof *f);
    if (!f) { over(p, "no room in memory"); return; }
    SDL_strlcpy(f->name, where, sizeof f->name);
    f->thread = SDL_CreateThread(finds, "finds a host", f);
    if (f->thread) SDL_DetachThread(f->thread); else finds(f);
}

/* ---- each time round */
/* On to the next of a name's addresses when nobody answers at this one. */
static void goes_there(OhbParty *p) {
    Finder *f = p->finder;
    if (f && SDL_GetAtomicInt(&f->done)) {
        SDL_memcpy(p->to, f->at, sizeof p->to), p->tos = f->n, p->trying = 0;
        forget_finder(p);
        if (!p->tos) { over(p, "There is no such address."); return; }
        knocks(p);
    }
    if (!f && p->session.phase == OHB_KNOCKS && p->trying + 1 < p->tos && SDL_GetTicks() - p->tried > 2500) ohb_session_end(&p->session, ""), p->trying++, knocks(p);
}
int ohb_party_hears(OhbParty *p) {
    uint8_t bytes[OHB_PACKET + 1];
    OhbAddress from;
    if (!p->on) return 0;
    goes_there(p);
    if (!p->on || p->finder) return 0;
    for (int size, n = 0; n < 1000 && (size = ohb_udp_next(p->udp, &from, bytes, sizeof bytes)) > 0; n++) ohb_session_heard(&p->session, &from, bytes, size, now_us(p));
    const int due = ohb_session_due(&p->session, now_us(p));
    if (p->session.phase == OHB_FIGHTS && p->session.me >= 0 && ohb_party_flight(p)->scene->pilot[p->session.me].arms.hull > 0) p->killer[0] = 0;
    return due;
}
void ohb_party_flies(OhbParty *p, OhbAsk mine) { ohb_session_fly(&p->session, mine); }
void ohb_party_tells(OhbParty *p) {
    if (!p->on || p->finder) return;
    ohb_session_tell(&p->session, now_us(p));
    if (p->session.phase != OHB_GONE) return;
    char why[128];
    SDL_strlcpy(why, p->session.why, sizeof why), over(p, why);
}
int ohb_party_fights(const OhbParty *p) { return p->on && !p->finder && p->session.phase == OHB_FIGHTS && p->worlds; }
OhbFlight *ohb_party_flight(OhbParty *p) { return p->session.hosts ? &p->session.truth : &p->session.ahead; }
float ohb_party_part(const OhbParty *p) { return ohb_session_part(&p->session, now_us(p)); }

/* ---- in the house */
void ohb_party_looks_away(OhbParty *p) { ohb_udp_close(p->asks), p->asks = NULL, p->founds = 0; }
void ohb_party_looks(OhbParty *p) {
    const Uint64 now = SDL_GetTicks();
    uint8_t bytes[OHB_PACKET + 1];
    OhbAddress from;
    if (!p->asks && !(p->asks = ohb_udp_open(0, 1))) return;
    if (!p->asked || now - p->asked > 1500) {
        const int size = ohb_seek(bytes, OHB_PACKET, p->question = (uint32_t)ohb_udp_chance());
        ohb_udp_call(p->asks, OHB_PORT, bytes, size), p->asked = now;
    }
    for (int size; (size = ohb_udp_next(p->asks, &from, bytes, sizeof bytes)) > 0;) {
        OhbFound is;
        int i = 0;
        if (!ohb_sought(bytes, size, p->question, &is)) continue;
        for (; i < p->founds; i++) if (from.size == p->found[i].at.size && !memcmp(from.is, p->found[i].at.is, from.size)) break;
        /* The same one has answered from another of its addresses: once is enough. */
        for (int k = 0; k < p->founds && i == p->founds; k++) if (p->found[k].is.id == is.id) i = -1;
        if (i < 0 || i == OHB_PARTY_GAMES) continue;
        if (i == p->founds) p->founds++;
        OhbGame *g = &p->found[i];
        g->is = is, g->at = from, g->seen = now, g->ping = (int)(now - p->asked);
        ohb_udp_name(&from, g->where, sizeof g->where);
    }
    for (int i = 0; i < p->founds; i++) if (now - p->found[i].seen > 5000) p->found[i--] = p->found[--p->founds];
}
