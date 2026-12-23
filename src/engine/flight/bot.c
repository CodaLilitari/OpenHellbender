/* bot.c - see bot.h */
#include "bot.h"
#include "../math/way.h"

#include <math.h>
#include <string.h>

enum { UNIT = 0x10000, SEES = 75 /* units */, NEAR = 12, FOES = 12, LOST = 80 /* looks, 8 steps each */, TRIES = 500 };

static uint32_t chance(OhbBot *o, uint32_t of) {         /* 0 to of - 1 */
    o->chance ^= o->chance << 13, o->chance ^= o->chance >> 17, o->chance ^= o->chance << 5;
    return o->chance % of;
}
void ohb_bot_begin(OhbBot *o, uint32_t from, int32_t skill) {
    memset(o, 0, sizeof *o);
    o->chance = from ? from : 1, o->skill = skill < 0 ? 0 : skill > 3 ? 3 : skill, o->after = o->door.cell = -1;
}

/* ---- what is in the way ------------------------------------------------ */
static float length(const float v[3]) { return sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
static void way_to(const int32_t from[3], const int32_t to[3], float out[3]) { for (int i = 0; i < 3; i++) out[i] = (float)ohb_less(to[i], from[i]) / UNIT; }
static float along(const OhbShip *s, const float way[3], int axis) {
    return (way[0] * (float)s->axis[0][axis] + way[1] * (float)s->axis[1][axis] + way[2] * (float)s->axis[2][axis]) / UNIT;
}
/* How much of a way is free: a trace goes no farther than a cell at once. */
static float open_for(const OhbSolids *all, const int32_t at[3], const float way[3], uint32_t look, OhbHit *hit) {
    const int parts = (int)(length(way) / 6.0f) + 1;
    int32_t from[3] = { at[0], at[1], at[2] }, to[3];
    for (int k = 1; k <= parts; k++) {
        for (int i = 0; i < 3; i++) to[i] = ohb_add(at[i], (int32_t)(way[i] * UNIT * (float)k / (float)parts));
        *hit = (OhbHit){ .when = UNIT };
        ohb_trace(all, from, to, look, hit);
        if (hit->hit) return ((float)(k - 1) + (float)hit->when / UNIT) / (float)parts;
        memcpy(from, to, sizeof from);
    }
    return 1.0f;
}
/* How much of it is, so far ahead, so much to the right and up. */
static float room(const OhbSolids *all, const OhbShip *s, float right, float up, float far) {
    const float size = far / sqrtf(1 + right * right + up * up);
    float way[3];
    OhbHit hit;
    for (int i = 0; i < 3; i++) way[i] = ((float)s->axis[i][2] + (float)s->axis[i][0] * right + (float)s->axis[i][1] * up) / UNIT * size;
    return open_for(all, s->at, way, OHB_SOLID_ALL, &hit);
}
/* Nothing of the level is between two places, but for the thing or the box that is there. */
static int in_sight(const OhbSolids *all, const int32_t from[3], const int32_t to[3]) {
    float way[3];
    OhbHit hit;
    way_to(from, to, way);
    return open_for(all, from, way, OHB_SOLID_ALL & ~OHB_SOLID_THINGS, &hit) >= 1;
}
/* His ship fits through from where it is: four of its corners, as they look from there. */
static int fits(const OhbSolids *all, const int32_t from[3], const int32_t to[3]) {
    float way[3];
    way_to(from, to, way);
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]), size = length(way) + 0.001f;
    const float x = flat > 0.1f ? way[2] / flat : 1, z = flat > 0.1f ? -way[0] / flat : 0;                /* to the right of it, */
    const float up[3] = { -way[1] / size * -z, flat / size, -way[1] / size * x };                         /* and up */
    for (int k = 0; k < 4; k++) {
        const float a = k & 1 ? 0.95f : -0.95f, b = k & 2 ? 0.95f : -0.95f;
        const float off[3] = { x * a + up[0] * b, up[1] * b, z * a + up[2] * b };
        int32_t at[3];
        OhbHit hit;
        for (int i = 0; i < 3; i++) at[i] = ohb_add(from[i], (int32_t)(off[i] * UNIT));
        if (open_for(all, at, way, OHB_SOLID_ALL, &hit) < 1) return 0;
    }
    return 1;
}

/* ---- what he wants ----------------------------------------------------- */
typedef struct {
    int32_t at[3], velocity[3];
    float   near;                                        /* so near is near enough */
    int     shoots, sees;                                /* something to shoot at, and nothing is in between */
    int     moves;                                       /* it flies, so he flies past it and round */
} Wants;

/* Armed, and against them. */
static int is_foe(const OhbActorType *t) { return !t->friendly && t->reload > 0 && t->kind && t->kind != 9 && t->kind != 17 && t->kind != 18; }
static int flies(const OhbActorType *t) { return t->speed > 0 && t->kind != 47 && t->kind != 62; }             /* those walk */
static int is_whole(const OhbActor *a) { return a->toughness > 0 && a->state != OHB_STATE_RUIN && a->state != OHB_STATE_FALLS; }
/* Where to shoot at a thing. Its place is on the ground, and the middle of some is under it. */
static void middle_of(const OhbFlight *f, int32_t thing, int32_t out[3]) {
    const OhbActors *all = &f->scene->battle.actors;
    const OhbActor *a = &all->actor[thing];
    const OhbHeights h = ohb_heights(&f->world->terrain);
    const int32_t low = ohb_below(&h, a->at[0], a->at[1] + 2 * UNIT, a->at[2]) + UNIT;
    memcpy(out, a->at, 3 * sizeof *out), out[1] += ohb_actor_type(all, a)->middle[1];
    if (out[1] < low) out[1] = low;
}
/* What they have to destroy that is next in a list. */
static int is_sought(const OhbBattle *b, int32_t goal, int32_t thing) {
    const OhbGoal *g = &b->goal[goal];
    if (g->aim == OHB_GUARDIAN || g->aim == OHB_DESTROY_ONE) return g->number[0] == thing;
    for (int32_t i = 1; g->aim == OHB_DESTROY && i <= g->number[0]; i++) if (g->number[i] == thing) return 1;
    return 0;
}
/* The nearest of the things that he can see and that somebody ought to shoot at; what his player has as his target comes first. */
static int32_t foe(const OhbFlight *f, const OhbSolids *all, const int32_t at[3], int pilot, int with) {
    const OhbBattle *b = &f->scene->battle;
    const int32_t now = b->pilot[with < 0 ? pilot : with].now, his = with < 0 ? -1 : b->pilot[with].arms.target;
    int32_t one[FOES], far[FOES], n = 0;
    for (int32_t i = 0; i < b->actors.nears; i++) {
        const OhbActor *a = ohb_actor_near(&b->actors, i);
        const int32_t thing = (int32_t)(a - b->actors.actor), is = ohb_far(at, a->at) / (thing == his ? 4 : 1);
        if (!is_whole(a) || is > SEES * UNIT || (!is_foe(ohb_actor_type(&b->actors, a)) && !is_sought(b, now, thing))) continue;
        int32_t k = n < FOES ? n++ : FOES - 1;
        if (k == FOES - 1 && far[k] <= is && n == FOES) continue;
        for (; k > 0 && far[k - 1] > is; k--) far[k] = far[k - 1], one[k] = one[k - 1];
        far[k] = is, one[k] = thing;
    }
    for (int32_t k = 0; k < n; k++) {
        int32_t there[3];
        middle_of(f, one[k], there);
        if (in_sight(all, at, there)) return one[k];
    }
    return -1;
}
/* What he is to do himself: where that is, and whether to shoot there. Of several things it is the nearest. */
static void to_do(const OhbFlight *f, const OhbPilot *me, const int32_t at[3], Wants *w) {
    const OhbBattle *b = &f->scene->battle;
    const OhbHeights h = ohb_heights(&f->world->terrain);
    const OhbGoal *g = &b->goal[me->now];
    int32_t thing = g->aim == OHB_GUARDIAN || g->aim == OHB_DESTROY_ONE ? g->number[0] : -1;
    for (int32_t i = 1; g->aim == OHB_DESTROY && i <= g->number[0]; i++) if (is_whole(&b->actors.actor[g->number[i]]) &&
        (thing < 0 || ohb_far(at, b->actors.actor[g->number[i]].at) < ohb_far(at, b->actors.actor[thing].at))) thing = g->number[i];
    if (thing >= 0) { middle_of(f, thing, w->at), w->shoots = 1, w->near = 20; return; }
    memcpy(w->at, ohb_goal_place(b, me->now), sizeof w->at);
    if (g->aim == OHB_WAY_DOWN) w->at[1] = at[1] < 0 ? at[1] : -4 * UNIT;
    if (g->aim == OHB_WAY_UP || (g->aim == OHB_CHECKPOINT && w->at[1] >= 0)) {                       /* over the roofs, too */
        const int32_t low = ohb_below(&h, w->at[0], OHB_OPEN, w->at[2]);
        w->at[1] = (low < 0 ? 0 : low) + 14 * UNIT;
    }
    if (g->aim == OHB_JUMP) w->at[1] += 9 * UNIT;
}
/* Beside his player and a little behind; and where there is no room for that, behind him. */
static void stays_with(const OhbFlight *f, const OhbSolids *all, int pilot, int with, Wants *w) {
    const OhbShip *his = &f->several.ship[with];
    const int side = pilot & 1 ? 1 : -1, row = pilot / 2 + 1;
    int32_t to[3];
    for (int i = 0; i < 3; i++) to[i] = ohb_add(his->at[i], his->axis[i][0] * side * row * 8 - his->axis[i][2] * row * 6 + (i == 1) * 2 * UNIT);
    memcpy(w->velocity, his->velocity, sizeof w->velocity);
    if (his->at[1] >= 0 && fits(all, his->at, to)) memcpy(w->at, to, sizeof to), w->near = 3;
    else memcpy(w->at, his->at, sizeof w->at), w->near = (float)(NEAR + 5 * row);
}

/* ---- his way ----------------------------------------------------------- */
/* Over the ground he flies straight, and over the hills between. */
static void over_hills(const OhbHeights *h, const int32_t at[3], const int32_t to[3], float low, int32_t next[3]) {
    float way[3];
    way_to(at, to, way);
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]);
    int32_t high = -OHB_OPEN;
    memcpy(next, to, 3 * sizeof *next);
    if (flat <= low) return;
    for (int k = 0; k < 5; k++) {
        const int32_t x = ohb_add(at[0], (int32_t)(way[0] / flat * (float)(k * 9) * UNIT)), z = ohb_add(at[2], (int32_t)(way[2] / flat * (float)(k * 9) * UNIT)), ground = ohb_ground_at(h, x, z);
        if (ground > high) high = ground;
    }
    next[0] = ohb_add(at[0], (int32_t)(way[0] / flat * 40 * UNIT)), next[2] = ohb_add(at[2], (int32_t)(way[2] / flat * 40 * UNIT)), next[1] = high + 20 * UNIT;
}
/* Where he flies to just now, to get there: as far on the way as his ship fits through straight. */
static void looks(OhbBot *o, OhbWays *ways, const OhbFlight *f, const OhbSolids *all, const int32_t at[3], const Wants *w) {
    const OhbQuakes *q = &f->world->quakes;
    const OhbHeights h = all->ground;
    OhbWay way;
    o->waits = o->opens = 0, o->close = at[1] < 0;
    if (at[1] >= 0 && w->at[1] >= 0) over_hills(&h, at, w->at, w->shoots ? 45 : 60, o->next); else memcpy(o->next, w->at, sizeof o->next);
    o->lost++;
    if (!ways || w->sees || fits(all, at, w->at)) { o->lost = 0, o->door.cell = -1; return; }
    ohb_ways_look(ways, &h, q, f->several.steps);
    if (o->door.cell >= 0 && (o->tries++ > TRIES || !ohb_ways_shut(ways, &h, q, &o->door))) o->door.cell = -1;
    if (!ohb_ways_find(ways, &h, q, at, w->at, &way)) { o->door.cell = -1; return; }
    o->lost = 0;
    if (way.door.cell < 0 && way.points == 1) return;
    if (o->door.cell < 0 && way.door.cell >= 0 && way.points < 14) o->door = way.door, o->tries = 0;   /* near enough to get through it once it is open */
    if (o->door.cell >= 0) {
        OhbWay there;
        const int how = ohb_ways_open(ways, &h, q, &o->door, at, o->next, &there);
        if (how == 2) { o->opens = o->close = 1; return; }
        if (how < 0) { o->door.cell = -1; return; }      /* another way, when he looks again */
        if (how) way = there;
    }
    int k = 0;
    while (k + 1 < way.points && fits(all, at, way.point[k + 1])) k++;
    if (!way.points) { memcpy(o->next, at, sizeof o->next), o->waits = 1; return; }
    o->waits = way.door.cell >= 0 && k == way.points - 1;
    if (at[1] >= 0 && ohb_far(at, way.point[k]) > 60 * UNIT) over_hills(&h, at, way.point[k], 60, o->next); else memcpy(o->next, way.point[k], sizeof o->next), o->close = 1;
}

/* ---- his hands --------------------------------------------------------- */
static int16_t stick(float v) { return (int16_t)(32767.0f * (v > 1 ? 1 : v < -1 ? -1 : v)); }
static const struct { float turns, off; int32_t shoots; } k_can[4] = { { 1.2f, 0.10f, 25 }, { 1.8f, 0.06f, 45 }, { 2.4f, 0.03f, 70 }, { 3.0f, 0.015f, 100 } };

/* A friend of theirs would feel it: he is before the guns, or (missiles) beside what they would go after. */
static int harms_friend(const OhbBattle *b, const OhbShip *ship, const int32_t to[3], int missiles) {
    for (int32_t i = 0; i < b->actors.nears; i++) {
        const OhbActor *a = ohb_actor_near(&b->actors, i);
        const OhbActorType *t = ohb_actor_type(&b->actors, a);
        float way[3];
        if (!t->friendly || !is_whole(a)) continue;
        way_to(missiles ? to : ship->at, a->at, way), way[1] += (float)t->middle[1] / UNIT;
        const float wide = (float)t->radius / UNIT + (missiles ? 12 : 3), ahead = missiles ? 0 : along(ship, way, 2), far = length(way);
        if (missiles ? far < wide : ahead > 0 && ahead < 150 && far * far - ahead * ahead < wide * wide) return 1;
    }
    return 0;
}
/* What for: missiles that find it when it is far, rockets when it is near and ahead, and else the guns. */
static void shoots(OhbBot *o, const OhbPilot *me, float far, float ahead, int friends, OhbAsk *a) {
    const int32_t (*left)[2] = me->arms.ammunition;
    int32_t weapon = OHB_ARM_VALKYRIE;
    if (o->opens || friends) {}
    else if (far > 50 && left[OHB_ARM_CLUSTER][0]) weapon = OHB_ARM_CLUSTER;
    else if (far > 40 && left[OHB_ARM_VIPER][0]) weapon = OHB_ARM_VIPER;
    else if (far > 40 && left[OHB_ARM_CRUISE][0]) weapon = OHB_ARM_CRUISE;
    else if (far < 45 && left[OHB_ARM_DEAD_ON][0] && ahead > 0.99f) weapon = OHB_ARM_DEAD_ON;
    else if (left[OHB_ARM_RAPID_FIRE][0]) weapon = OHB_ARM_RAPID_FIRE;
    if (me->arms.weapon != weapon && me->arms.weapon != OHB_ARM_TURBO && !(o->since % 20)) a->chosen = (uint8_t)weapon;
    if (ahead > (o->opens ? 0.995f : 0.97f - 0.04f * (float)(3 - o->skill)) && far < 150 && (o->opens || (int32_t)chance(o, 100) < k_can[o->skill].shoots) &&
        (!friends || (me->arms.weapon != OHB_ARM_CLUSTER && me->arms.weapon != OHB_ARM_VIPER && me->arms.weapon != OHB_ARM_CRUISE))) a->does |= OHB_ASKS_FIRE;
    if (me->arms.weapon_energy < 0x6000 && me->arms.energy > 0x8000 && !(o->since % 30)) a->does |= OHB_ASKS_TO_WEAPONS;
    if (me->arms.shield < 0x6000 && me->arms.energy > 0x8000 && o->since % 30 == 15) a->does |= OHB_ASKS_TO_SHIELD;
}
/* Not into what stands in the way: to the side with the most room. */
static void veers(OhbBot *o, const OhbSolids *all, const OhbShip *ship, float turn, float climb, int32_t steps) {
    static const float side[8][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { 1, -1 }, { -1, -1 } };
    float best = -1;
    for (int i = 0; i < 8; i++) {
        const float here = room(all, ship, side[i][0], side[i][1], 26) + (side[i][0] * turn + side[i][1] * climb > 0 ? 0.1f : 0) + (float)chance(o, 100) / 2000.0f;
        if (here > best) best = here, o->veer[0] = (int32_t)side[i][0], o->veer[1] = (int32_t)side[i][1];
    }
    o->veers = steps + (int32_t)chance(o, 12);
}
OhbAsk ohb_bot_asks(OhbBot *o, OhbWays *ways, const OhbFlight *f, int pilot, int with) {
    const OhbScene *s = f->scene;
    const OhbBattle *b = &s->battle;
    const OhbPilot *me = &s->pilot[pilot];
    const OhbShip *ship = &f->several.ship[pilot];
    const int together = b->sides == OHB_TOGETHER;
    OhbAsk a = { 0, 0, 0, OHB_ASKS_LEVEL, 0, 0 };
    if (me->arms.hull <= 0) {                            /* another ship, soon */
        o->after = -1, o->veers = o->stuck = 0;
        if (!chance(o, 40)) a.does |= OHB_ASKS_FIRE;
        return a;
    }
    const OhbSolids all = ohb_scene_solids(s);
    const int fresh = !((f->several.steps + (uint32_t)pilot) % 8);   /* he looks about him so often */
    Wants w = { .near = 0 };
    o->since++;
    if (together) {
        if (o->after >= 0 && !is_whole(&b->actors.actor[o->after])) o->after = -1;
        if (fresh && (o->after < 0 || o->since % 64 < 8)) o->after = foe(f, &all, ship->at, pilot, with);
        if (with >= 0 && (o->after < 0 || ohb_far(ship->at, f->several.ship[with].at) > (SEES + 25) * UNIT)) o->after = -1, stays_with(f, &all, pilot, with, &w);
        else if (o->after < 0) to_do(f, me, ship->at, &w);
        else {
            const OhbActor *it = &b->actors.actor[o->after];
            const OhbActorType *t = ohb_actor_type(&b->actors, it);
            middle_of(f, o->after, w.at), w.shoots = 1, w.moves = flies(t), w.near = w.moves ? 0 : 20;
            for (int i = 0; i < 3 && w.moves; i++) for (int k = 0; k < 3; k++) w.velocity[i] += (int32_t)((int64_t)it->axis[i][k] * it->velocity[k] / UNIT);
        }
    } else {
        if (o->after < 0 || !ohb_flies(b, o->after) || s->pilot[o->after].hidden || o->since > 600) o->after = ohb_nearest(b, ship->at, pilot), o->since = 0;
        if (o->after >= 0) memcpy(w.at, f->several.ship[o->after].at, sizeof w.at), memcpy(w.velocity, f->several.ship[o->after].velocity, sizeof w.velocity), w.shoots = w.moves = 1;
        else for (int i = 0; i < 3; i++) w.at[i] = ohb_add(ship->at[i], ship->axis[i][2] * 40);
    }
    if (fresh) o->sees = (int32_t)w.shoots && in_sight(&all, ship->at, w.at);
    w.sees = o->sees && w.shoots;
    if (fresh || !o->since) looks(o, ways, f, &all, ship->at, &w);
    const int under = ship->at[1] < 0 || o->close;       /* where he has to fly with care */

    float way[3], there[3];
    way_to(ship->at, w.at, there);
    const float far = length(there);
    const int straight = w.sees && far < 150 && !(w.at[1] >= 0 && !under && far > 60 && !w.moves);   /* he has it before him */
    if (straight) {                                      /* where it will be when a bolt gets there */
        for (int i = 0; i < 3; i++) way[i] = there[i] + (float)w.velocity[i] / UNIT * far / 128;
    } else way_to(ship->at, o->next, way);
    if (o->since % 45 == 1) for (int i = 0; i < 2; i++) o->aim[i] = ((float)chance(o, 2001) / 1000.0f - 1.0f) * k_can[o->skill].off;

    const float size = length(way) + 0.001f, ahead = along(ship, way, 2) / size, right = along(ship, way, 0) / size, up = along(ship, way, 1) / size;
    float turn = right + (straight ? o->aim[0] : 0), climb = up + (straight ? o->aim[1] : 0);
    if (ahead < 0) turn = turn < 0 ? -1.0f : 1.0f;       /* it is behind: round */
    const float free = room(&all, ship, 0, 0, under ? 8 : 22);
    if (together && b->goal[me->now].aim == OHB_BEACON_HERE && with < 0 && fabsf(there[0]) < 7 && fabsf(there[2]) < 7 && !(o->since % 30)) a.does |= OHB_ASKS_BEACON;

    /* How fast: full, but for bends, for what he stops before, and for what he would fly into. */
    float speed = 1;
    if (o->opens || (straight && !w.moves && under && far < w.near + 4)) speed = 0;
    else if (!straight && (o->waits ? size < 9 : !w.shoots && far < w.near)) speed = 0;
    else if (under) speed = ahead > 0.95f ? (size > 16 ? 1 : 0.35f + size / 25) : ahead > 0.7f ? 0.3f : 0.06f;
    else if (straight) speed = far < 40 ? 0.62f : 1;
    else if (!w.shoots && !w.near && size < 40 && ahead < 0.95f) speed = ahead > 0.7f ? 0.4f : 0.1f;                 /* he has to meet that */
    if (!straight && with >= 0 && o->after < 0 && !under && far < 30) speed = ahead > 0.3f ? length((float[3]){ (float)w.velocity[0] / UNIT, (float)w.velocity[1] / UNIT, (float)w.velocity[2] / UNIT }) / 16 + (far - w.near) / 24 : 0.1f;
    if (free < (under ? 0.6f : 0.5f) && speed > 0.31f) speed = under ? 0.1f : 0.31f;

    /* He goes round what he would fly into, and flies off when he has been in one place for too long. */
    if (!(o->since % 60)) {
        o->stuck = speed > 0.05f && ohb_far(ship->at, o->was) < 2 * UNIT ? o->stuck + 1 : 0;
        memcpy(o->was, ship->at, sizeof o->was);
        if (o->stuck > 2) veers(o, &all, ship, turn, climb, 40), o->stuck = 0;
    }
    if (o->opens) o->veers = 0;
    if (!under && !o->opens && free < 1 && o->veers <= 0) veers(o, &all, ship, turn, climb, 12);
    if (straight && !w.moves && !under && far < 22 && o->veers <= 0) o->veers = 50, o->veer[0] = (int32_t)chance(o, 3) - 1, o->veer[1] = 1;   /* away over it, and back */
    const int off = o->veers-- > 0;
    if (off) turn = (float)o->veer[0], climb = (float)o->veer[1], speed = speed < 0.4f ? 0.4f : speed;
    else if (straight && w.moves && far < 14 && ahead > 0) turn += 0.6f;                        /* past him, not through him */
    const float turns = off ? 1 : straight || under ? k_can[o->skill].turns : 1.8f;
    a.turn = stick(turn * turns), a.up = stick(climb * turns);

    const int32_t wants = (int32_t)(0xFFFF * (speed > 1 ? 1 : speed < 0 ? 0 : speed));
    if (ship->throttle < wants - 0x800 || (wants == 0xFFFF && ship->throttle < wants)) a.does |= OHB_ASKS_FASTER;
    if (ship->throttle > wants + 0x800 || (!wants && ship->throttle)) a.does |= OHB_ASKS_SLOWER;
    if (far > 160 && !under && free >= 1 && ahead > 0.9f && me->arms.ammunition[OHB_ARM_TURBO][0] > 0x2000) a.does |= OHB_ASKS_TURBO;
    if (o->lost > LOST && together) for (int i = 0; i < OHB_PILOTS; i++) if (i != pilot && ohb_flies(b, i)) { a.does |= OHB_ASKS_ANOTHER, o->lost = 0; break; }   /* he is shut in: another ship, where they began */
    if ((straight || o->opens) && !harms_friend(b, ship, NULL, 0)) shoots(o, me, straight ? far : size, ahead, straight && harms_friend(b, ship, w.at, 1), &a);
    return a;
}
