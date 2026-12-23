/* match.c - see match.h */
#include "match.h"
#include "../math/way.h"

#include <stddef.h>
#include <string.h>

enum { UNIT = 0x10000, STEP = UNIT / 60, AGAIN = 5 * UNIT, AGAIN_SOONER = 3 * UNIT / 2, SAFE = 2 * UNIT, NEXT_FIGHT = 12 * UNIT, CLEAR = 80 * UNIT };

/* ---- what they ask ----------------------------------------------------- */
static int16_t part(int32_t of) {                        /* of a control's whole way */
    of = of > OHB_FULL ? OHB_FULL : of < -OHB_FULL ? -OHB_FULL : of;
    return (int16_t)((int64_t)of * 32767 / OHB_FULL);
}
OhbAsk ohb_ask(const OhbControls *c, const OhbTriggers *t) {
    const int32_t *k = c->held;
    OhbAsk a = { part(k[OHB_SHIP_RIGHT] - k[OHB_SHIP_LEFT] + c->turn), part(k[OHB_SHIP_UP] - k[OHB_SHIP_DOWN] + c->nose_up), part(k[OHB_SHIP_ROLL_RIGHT] - k[OHB_SHIP_ROLL_LEFT] + c->roll), 0, 0, 0 };
    const struct { int on, bit; } bits[] = {
        { t->fire, OHB_ASKS_FIRE }, { t->turbo, OHB_ASKS_TURBO }, { t->cloak, OHB_ASKS_CLOAK }, { c->faster, OHB_ASKS_FASTER }, { c->slower, OHB_ASKS_SLOWER }, { c->level, OHB_ASKS_LEVEL },
        { t->next, OHB_ASKS_NEXT }, { t->previous, OHB_ASKS_PREVIOUS }, { t->target, OHB_ASKS_TARGET }, { t->to_weapons, OHB_ASKS_TO_WEAPONS }, { t->to_shield, OHB_ASKS_TO_SHIELD },
        { t->headlight, OHB_ASKS_HEADLIGHT }, { t->next_goal, OHB_ASKS_NEXT_GOAL }, { t->previous_goal, OHB_ASKS_PREVIOUS_GOAL }, { t->beacon, OHB_ASKS_BEACON } };
    for (size_t i = 0; i < sizeof bits / sizeof *bits; i++) if (bits[i].on) a.does |= (uint16_t)bits[i].bit;
    for (int w = 1; w < 32; w++) if (t->chosen >> w & 1) a.chosen = (uint8_t)w;
    return a;
}
OhbAsk ohb_ask_on(OhbAsk a) {
    a.does &= OHB_ASKS_HELD, a.chosen = 0;
    return a;
}
static OhbControls controls(const OhbAsk *a) {
    OhbControls c = { .turn = a->turn * 2, .nose_up = a->up * 2, .roll = a->roll * 2, .boost = 1 };
    c.faster = (a->does & OHB_ASKS_FASTER) != 0, c.slower = (a->does & OHB_ASKS_SLOWER) != 0, c.level = (a->does & OHB_ASKS_LEVEL) != 0;
    return c;
}
static OhbTriggers triggers(const OhbAsk *a) {
    #define DOES(bit) ((a->does & (bit)) != 0)
    return (OhbTriggers){ .fire = DOES(OHB_ASKS_FIRE), .turbo = DOES(OHB_ASKS_TURBO), .cloak = DOES(OHB_ASKS_CLOAK), .chosen = a->chosen && a->chosen < 32 ? 1u << a->chosen : 0,
                          .next = DOES(OHB_ASKS_NEXT), .previous = DOES(OHB_ASKS_PREVIOUS), .target = DOES(OHB_ASKS_TARGET), .to_weapons = DOES(OHB_ASKS_TO_WEAPONS),
                          .to_shield = DOES(OHB_ASKS_TO_SHIELD), .headlight = DOES(OHB_ASKS_HEADLIGHT), .next_goal = DOES(OHB_ASKS_NEXT_GOAL), .previous_goal = DOES(OHB_ASKS_PREVIOUS_GOAL),
                          .beacon = DOES(OHB_ASKS_BEACON) };
    #undef DOES
}

/* ---- where one begins -------------------------------------------------- */
/* The arenas have eight places. A mission has one, and there they are beside each other. */
static void place(OhbFlight *f, int32_t pilot, int again) {
    OhbSeveral *m = &f->several;
    OhbBattle *b = &f->scene->battle;
    const OhbObjectiveFile *aim = f->world->objectives.aim;
    int32_t at[3] = { 0, 0, 0 }, angle[3] = { 0, 0, 0 }, pick = pilot;
    if (m->places > 1 && again) {                        /* by chance (0x4739B0), but not beside somebody who waits for him there */
        const int32_t first = b->host.chance(b->host.who) % m->places;
        pick = first;
        for (int32_t i = 0; i < m->places; i++) {
            const int32_t k = (first + i) % m->places;
            int clear = 1;
            for (int32_t o = 0; o < OHB_PILOTS; o++) clear &= !ohb_against(b, pilot, o) || !ohb_flies(b, o) || !ohb_within(m->ship[o].at, aim[k].at, CLEAR);
            if (clear) { pick = k; break; }
        }
    }
    if (m->places) memcpy(at, aim[pick % m->places].at, sizeof at), memcpy(angle, aim[pick % m->places].number, sizeof angle);
    const OhbHeights h = ohb_heights(&f->world->terrain);
    if (m->places < OHB_PILOTS) {
        int32_t axis[3][3];
        const int32_t side = pilot & 1 ? (pilot + 1) / 2 : -(pilot / 2), back = (pilot + 1) / 2;
        ohb_ship_axes(axis, angle);
        for (int i = 0; i < 3; i++) at[i] += axis[i][0] * side * 6 - axis[i][2] * back * 4;
    }
    at[1] = ohb_below(&h, at[0], at[1], at[2]) + 16 * UNIT;
    ohb_ship_place(&m->ship[pilot], at, angle);
    m->last[pilot] = m->ship[pilot];
}
/* A whole ship, and what one begins with. */
static void begins(OhbFlight *f, int32_t pilot, int again) {
    OhbSeveral *m = &f->several;
    OhbBattle *b = &f->scene->battle;
    const int32_t was = b->me;
    place(f, pilot, again);
    ohb_as(b, pilot);
    memcpy(b->ship.at, m->ship[pilot].at, sizeof b->ship.at), memcpy(b->ship.angle, m->ship[pilot].angle, sizeof b->ship.angle), memcpy(b->ship.axis, m->ship[pilot].axis, sizeof b->ship.axis);
    *b->quarry = b->ship;
    memset(&b->player, 0, sizeof b->player);
    b->player.rate = m->ship[pilot].rate, b->ahead = 0, memset(b->velocity, 0, sizeof b->velocity);
    ohb_player_begin(b);
    b->arms.hull = OHB_FULL, b->arms.target = -1, b->player.safe = SAFE;
    ohb_as(b, was);
}
/* Who comes, who goes, and who has another ship or another team. 1: he is new. */
static int comes(OhbFlight *f, int32_t pilot, uint8_t here) {
    OhbPilot *p = &f->scene->pilot[pilot];
    const int32_t looks = here & 15, team = here >> 4, fresh = looks && !p->here;
    if (fresh) memset(p, 0, sizeof *p);
    p->here = looks > OHB_LOOKS ? 1 : looks, p->team = team, p->size = f->several.size[p->here];
    if (!looks) p->arms.hull = 0, p->hidden = 0;
    return fresh;
}

/* ---- a flight ---------------------------------------------------------- */
int ohb_match_begin(OhbFlight *f, OhbWorld *w, OhbScene *s, const OhbRules *rules) {
    static const char *const looks[OHB_LOOKS] = { "ship.bin", "netship2.bin", "netship3.bin", "netship4.bin", "netship5.bin", "netship6.bin", "netship7.bin", "netship8.bin", "netship9.bin" };
    if (!ohb_flight_begin(f, w, s, 1, NULL)) return 0;
    OhbSeveral *m = &f->several;
    m->rules = *rules;
    ohb_scene_several(s, rules->sides, rules->chance);
    if (rules->sides != OHB_TOGETHER) memset(s->goal, 0, sizeof s->goal), s->battle.goals = s->battle.now = 0;
    while (m->places < w->objectives.aims && m->places < OHB_PILOTS && w->objectives.aim[m->places].aim == OHB_START) m->places++;
    for (int i = 0; i < OHB_LOOKS; i++) {                /* as large as the others see them: the first is four times as large then (0x431158) */
        int32_t box[4][3];
        const int shape = ohb_world_shape(w, looks[i]);
        m->size[i + 1] = (shape < 0 ? 4 * UNIT : ohb_model_box(&w->shape[shape].model, box[0], box[1], box[2], box[3])) * (i ? 1 : 4);
    }
    s->local = -1;
    return 1;
}
/* A new fight, with everyone where he began. */
static void next_fight(OhbFlight *f) {
    OhbSeveral *m = &f->several;
    OhbScene *s = f->scene;
    m->over = m->time = 0, m->round++;
    memset(s->shot, 0, sizeof s->shot), memset(s->missile, 0, sizeof s->missile), memset(s->mine, 0, sizeof s->mine);
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        s->pilot[i].kills = s->pilot[i].deaths = 0;
        if (s->pilot[i].here) begins(f, i, 0);
    }
}
static void counts(OhbFlight *f) {
    OhbSeveral *m = &f->several;
    const OhbRules *r = &m->rules;
    if (r->sides == OHB_TOGETHER) return;
    if (m->over) {
        m->over += STEP;
        for (int i = 0; i < OHB_PILOTS; i++) f->scene->pilot[i].player.safe = SAFE;   /* nothing counts any more */
        if (m->over > NEXT_FIGHT) next_fight(f);
        return;
    }
    m->time += STEP;
    int over = r->seconds && m->time >= r->seconds * UNIT;
    for (int i = 0; i < OHB_PILOTS && r->kills && !over; i++) {
        int32_t kills = 0;
        for (int k = 0; k < OHB_PILOTS; k++) if (f->scene->pilot[k].here && (k == i || (r->sides == OHB_BY_TEAMS && f->scene->pilot[k].team == f->scene->pilot[i].team))) kills += f->scene->pilot[k].kills;
        over = f->scene->pilot[i].here && kills >= r->kills;
    }
    if (over) m->over = STEP;
}
void ohb_match_step(OhbFlight *f, const OhbAsk ask[OHB_PILOTS]) {
    OhbSeveral *m = &f->several;
    OhbScene *s = f->scene;
    OhbBattle *b = &s->battle;
    OhbSolids all = ohb_scene_solids(s);
    OhbTriggers t[OHB_PILOTS];
    int32_t there[OHB_PILOTS][3];
    int ships = 0, crushed[OHB_PILOTS] = { 0 }, fresh[OHB_PILOTS] = { 0 };
    ohb_as(b, -1);
    ohb_scene_begins(s, STEP);
    m->steps++;
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        if ((ask[i].here & 15) != s->pilot[i].here || ask[i].here >> 4 != s->pilot[i].team) fresh[i] = comes(f, i, ask[i].here);
        t[i] = triggers(&ask[i]);
        if (s->pilot[i].shield) s->pilot[i].shield = s->pilot[i].shield < STEP ? 0 : s->pilot[i].shield - STEP;
    }
    for (int32_t i = 0; i < OHB_PILOTS; i++) if (fresh[i]) begins(f, i, m->steps > 60);   /* later than the others: where he is not in somebody's way */
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        if (!s->pilot[i].here) continue;
        OhbShip *ship = &m->ship[i];
        m->last[i] = *ship;
        ohb_as(b, i);
        if (b->arms.hull > 0) {
            OhbControls c = controls(&ask[i]);
            OhbHit hit;
            if (b->arms.weapon == OHB_ARM_TURBO) c.boost = 3;
            ohb_ship_step(ship, &c, STEP);
            ohb_collide(ohb_flight_looks, &all, ship->at, m->last[i].at, &hit);
            ohb_scene_moved(s, ship, STEP, t[i].cloak);
        } else ohb_scene_lost(s, ship, STEP);
        ohb_as(b, -1);
        if (ohb_flies(b, i)) memcpy(there[ships++], ship->at, sizeof *there);
    }
    ohb_world_quakes(f->world, (const int32_t (*)[3])there, ships, STEP);
    for (int32_t i = 0; i < OHB_PILOTS; i++) if (ohb_flies(b, i)) crushed[i] = ohb_flight_squeeze(&all.ground, m->ship[i].at);
    ohb_world_step(f->world, NULL, STEP);
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        if (!ohb_flies(b, i)) continue;
        if (t[i].fire && s->pilot[i].player.safe && !m->over) s->pilot[i].player.safe = 0;   /* who shoots is no guest any more */
        ohb_as(b, i), ohb_scene_asks(s, &m->ship[i], &t[i], STEP), ohb_as(b, -1);
        if (crushed[i]) ohb_pilot_hurt(b, i, 3 * UNIT, -1);
    }
    ohb_scene_all(s, STEP);
    for (int32_t i = 0; i < OHB_PILOTS; i++) {
        OhbPilot *p = &s->pilot[i];
        if (!p->here) continue;
        ohb_as(b, i), ohb_scene_sees(s, &t[i]), ohb_as(b, -1);
        if (!(m->steps % 60) && i != s->local && p->arms.hull > 0 && p->arms.hull < 0x4000 && !p->hidden) ohb_flash(b, p->ship.at, p->size);   /* 0x435090 */
        if (p->arms.hull <= 0 && (p->player.gone > AGAIN || (p->player.gone > AGAIN_SOONER && t[i].fire))) begins(f, i, 1);
    }
    counts(f);
    ohb_match_look(f, s->local);
}
void ohb_match_look(OhbFlight *f, int pilot) {
    OhbScene *s = f->scene;
    s->local = pilot;
    if (pilot >= 0) f->ship = f->several.ship[pilot], f->last = f->several.last[pilot], s->turbo = s->pilot[pilot].turbo, s->headlight = s->pilot[pilot].headlight;
    ohb_as(&s->battle, pilot);
}
OhbFrame ohb_match_ship(const OhbFlight *f, int pilot, float part) { return ohb_flight_between(&f->several.last[pilot], &f->several.ship[pilot], part); }

/* ---- the level --------------------------------------------------------- */
static uint32_t add(uint32_t sum, const void *bytes, size_t size) {
    const uint8_t *b = (const uint8_t *)bytes;
    for (size_t i = 0; i < size; i++) sum = (sum ^ b[i]) * 16777619u;
    return sum;
}
uint32_t ohb_match_level(const OhbFlight *f) {
    const OhbWorld *w = f->world;
    const OhbActors *a = &f->scene->battle.actors;
    uint32_t sum = add(2166136261u, &w->terrain, offsetof(OhbTerrain, has_light));
    sum = add(sum, a->type, (size_t)a->types * sizeof *a->type), sum = add(sum, f->several.size, sizeof f->several.size);
    for (int i = 0; i < w->quakes.grounds + w->quakes.boxes; i++) {
        const OhbQuake *q = i < w->quakes.grounds ? &w->quakes.ground[i] : &w->quakes.box[i - w->quakes.grounds];
        const int32_t is[] = { q->on, q->high, q->low, q->number, q->x, q->z, q->x1, q->z1, q->layer, (int32_t)q->by, q->whom[0], q->whom[1], q->whom[2], q->wait, q->down_first, q->up, q->top, q->down, q->bottom,
                               q->often, q->at_once, q->both, q->breaks, q->is_switch, q->watches };
        sum = add(sum, is, sizeof is);
    }
    for (int i = 0; i < OHB_PATHS; i++) sum = add(sum, w->path[i].point, (size_t)w->path[i].points * sizeof *w->path[i].point);
    return sum;
}

/* ---- who is first ------------------------------------------------------ */
int32_t ohb_match_score(const OhbFlight *f, int pilot) {
    const OhbPilot *p = f->scene->pilot;
    if (f->several.rules.sides != OHB_BY_TEAMS) return p[pilot].kills * 2 - p[pilot].deaths;
    int32_t sum = 0;
    for (int i = 0; i < OHB_PILOTS; i++) if (p[i].here && p[i].team == p[pilot].team) sum += p[i].kills * 2 - p[i].deaths;
    return sum;
}
int ohb_match_ahead(const OhbFlight *f, int one, int other) {
    const OhbPilot *a = &f->scene->pilot[one], *b = &f->scene->pilot[other];
    const int32_t x = ohb_match_score(f, one), y = ohb_match_score(f, other), mine = a->kills * 2 - a->deaths, its = b->kills * 2 - b->deaths;
    return x != y ? x > y : a->team != b->team ? a->team < b->team : mine != its ? mine > its : one < other;
}
