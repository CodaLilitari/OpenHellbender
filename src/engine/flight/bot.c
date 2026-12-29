/* bot.c - see bot.h */
#include "bot.h"
#include "../math/way.h"

#include <math.h>
#include <string.h>

enum { UNIT = 0x10000, NEARLY = UNIT * 19 / 20 /* half a ship */, SEES = 75 /* units */, NEAR = 12, FOES = 12, LOST = 80 /* looks, 8 steps each */, TRIES = 500, GIVE_UP = 2, VAIN = 600 /* steps */, JAMS = 8 };

static uint32_t chance(OhbBot *o, uint32_t of) {         /* 0 to of - 1 */
    o->chance ^= o->chance << 13, o->chance ^= o->chance >> 17, o->chance ^= o->chance << 5;
    return o->chance % of;
}
void ohb_bot_begin(OhbBot *o, uint32_t from, int32_t skill) {
    memset(o, 0, sizeof *o);
    o->chance = from ? from : 1, o->skill = skill < 0 ? 0 : skill > 3 ? 3 : skill, o->after = o->door.cell = o->been = -1;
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
/* His ship fits through from where it is: all its corners do. To the level it is a cube that never turns (collide.c), and so it takes more room aslant. */
static float corners(const OhbSolids *all, const int32_t from[3], const float way[3], float clear, int distance) {
    for (int k = 0; k < 8; k++) {
        int32_t at[3];
        OhbHit hit;
        for (int i = 0; i < 3; i++) at[i] = ohb_add(from[i], k >> i & 1 ? NEARLY : -NEARLY);
        const float part = open_for(all, at, way, OHB_SOLID_ALL, &hit);
        if (part < clear) {
            if (!distance) return 0;
            clear = part;
        }
    }
    return clear;
}
static int fits(const OhbSolids *all, const int32_t from[3], const int32_t to[3]) {
    float way[3];
    way_to(from, to, way);
    return corners(all, from, way, 1, 0) >= 1;
}
/* The same for a place he picks himself. Nothing stops a trace that
 * begins within a box, or right on its side. */
static int gets_to(const OhbSolids *all, const int32_t from[3], const int32_t to[3]) {
    const OhbHeights *h = &all->ground;
    return ohb_below(h, to[0], to[1], to[2]) <= to[1] && ohb_above(h, to[0], to[1], to[2]) >= to[1] && fits(all, from, to);
}

/* The agent can also ask how far it can go. Include the centre ray,
 * since a small object can fit between all four corner rays. */
int32_t ohb_bot_clearance(const OhbFlight *f, const int32_t offset[3]) {
    const OhbSolids all = ohb_scene_solids(f->scene);
    const float way[3] = { (float)offset[0] / UNIT, (float)offset[1] / UNIT, (float)offset[2] / UNIT };
    OhbHit hit;
    const float middle = open_for(&all, f->ship.at, way, OHB_SOLID_ALL, &hit);
    return (int32_t)(corners(&all, f->ship.at, way, middle, 1) * UNIT);
}

/* ---- what he wants ----------------------------------------------------- */
typedef struct {
    int32_t at[3], velocity[3];
    float   near;                                        /* so near is near enough */
    int     shoots, sees;                                /* something to shoot at, and nothing is in between */
    int     checkpoint;                                  /* reach the circle before time runs out */
    int     laser;                                       /* what he faces resists the cannon */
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
/* A moving objective needs the same lead as any other ship. The
 * cannon and the lasers have different effects on the same armour. */
static void attacks(const OhbFlight *f, int32_t thing, Wants *w) {
    const OhbActors *all = &f->scene->battle.actors;
    const OhbActor *it = &all->actor[thing];
    const OhbActorType *t = ohb_actor_type(all, it);
    middle_of(f, thing, w->at);
    w->shoots = 1, w->moves = flies(t), w->near = w->moves ? 0 : 20;
    /* An articulated model takes the raw damage on its parts before
     * armour is applied (scene.c, parts_hit). Prefer the faster cannon. */
    w->laser = t->laser > 2 * (int64_t)t->cannon && !it->part[0];
    for (int i = 0; i < 3 && w->moves; i++) for (int k = 0; k < 3; k++)
        w->velocity[i] += (int32_t)((int64_t)it->axis[i][k] * it->velocity[k] / UNIT);
}
/* What they have to destroy that is next in a list. */
static int is_sought(const OhbBattle *b, int32_t goal, int32_t thing) {
    const OhbGoal *g = &b->goal[goal];
    if (g->aim == OHB_GUARDIAN || g->aim == OHB_DESTROY_ONE) return g->number[0] == thing;
    for (int32_t i = 1; g->aim == OHB_DESTROY && i <= g->number[0]; i++) if (g->number[i] == thing) return 1;
    return 0;
}
/* That quake raises a floor, or lets down a roof, as far as one of them. */
static int crushes(const OhbFlight *f, const OhbQuake *g) {
    const int mask = OHB_CELLS - 1, floor = g->layer == OHB_QUAKE_FLOOR;
    if (!g->on || g->by != OHB_BY_A_NUMBER || !g->whom[0] || (!floor && g->layer != OHB_QUAKE_CEILING)) return 0;
    const OhbCave *now = &f->world->terrain.cave[g->z1 & mask][g->x1 & mask];
    if (floor ? now->floor >= g->high : now->ceiling <= g->low) return 0;            /* the other way it is a door */
    for (int i = 0; i < OHB_PILOTS; i++) {
        const int32_t *at = f->several.ship[i].at;
        if (ohb_flies(&f->scene->battle, i) && at[1] < 0 && (floor ? at[1] <= g->high * 256 : at[1] >= g->low * 256) &&
            ((ohb_cell(at[0]) + 1 - g->x) & mask) <= ((g->x1 - g->x) & mask) + 2 &&
            ((ohb_cell(at[2]) + 1 - g->z) & mask) <= ((g->z1 - g->z) & mask) + 2) return 1;
    }
    return 0;
}
/* A stray shot can bring the floor and the roof together on the whole
 * squadron. There is a switch for that near the line from there on, so far
 * off it and more with the way. */
static int trap(const OhbFlight *f, const int32_t at[3], const float aim[3], float off, float spread) {
    const OhbQuakes *q = &f->world->quakes;
    if (at[1] >= 0) return 0;
    for (int i = 0; i < q->grounds; i++) if (crushes(f, &q->ground[i])) for (int j = 0; j < q->boxes; j++) {
        const OhbQuake *s = &q->box[j];
        if (!s->on || s->by != OHB_BY_A_SHOT || s->number != q->ground[i].whom[0] || (s->layer & 255) != 2) continue;
        const int32_t center[3] = { (s->x * 8 + 4) * UNIT, (s->bottom_now + s->top_now) * 128, (s->z * 8 + 4) * UNIT };
        float it[3];
        way_to(at, center, it);
        const float ahead = (aim[0] * it[0] + aim[1] * it[1] + aim[2] * it[2]) / (length(aim) + 0.001f), wide = off + spread * ahead;
        if (ahead > 0 && length(it) * length(it) - ahead * ahead < wide * wide) return 1;
    }
    return 0;
}
/* He leaves an optional target alone when there is one behind it. */
static int trap_behind(const OhbFlight *f, const int32_t at[3], const int32_t to[3]) {
    float way[3];
    way_to(at, to, way);
    return trap(f, at, way, 10, 0.12f);
}
/* The nearest of the things that he can see and that somebody ought to shoot at; what his player has as his target comes first. */
static int32_t foe(const OhbFlight *f, const OhbSolids *all, const int32_t at[3], int pilot, int with) {
    const OhbBattle *b = &f->scene->battle;
    const int32_t now = b->pilot[with < 0 ? pilot : with].now, his = with < 0 ? -1 : b->pilot[with].arms.target;
    int32_t one[FOES], far[FOES], n = 0;
    for (int32_t i = 0; i < b->actors.nears; i++) {
        const OhbActor *a = ohb_actor_near(&b->actors, i);
        const int32_t thing = (int32_t)(a - b->actors.actor);
        if (!is_whole(a) || a->hidden) continue;
        const int wanted = is_sought(b, now, thing);
        /* Help finish what our player has reached. A turret behind the
         * party can otherwise occupy all three escorts while he fights
         * alone. A target he has locked on to still takes precedence. */
        const int help = with >= 0 && wanted && ohb_far(f->several.ship[with].at, a->at) < 100 * UNIT;
        const int32_t is = ohb_far(at, a->at) / (thing == his ? 4 : help ? 2 : 1);
        if (is > SEES * UNIT || (!wanted && !is_foe(ohb_actor_type(&b->actors, a)))) continue;
        if (n == FOES && far[FOES - 1] <= is) continue;
        int32_t k = n < FOES ? n++ : FOES - 1;
        for (; k > 0 && far[k - 1] > is; k--) far[k] = far[k - 1], one[k] = one[k - 1];
        far[k] = is, one[k] = thing;
    }
    for (int32_t k = 0; k < n; k++) {
        int32_t there[3];
        middle_of(f, one[k], there);
        if (in_sight(all, at, there) && (is_sought(b, now, one[k]) || !trap_behind(f, at, there))) return one[k];
    }
    return -1;
}
/* They were told to leave the caves before that one. Whoever did so first did it for all of them. */
static int is_outside(const OhbBattle *b, int32_t goal) {
    while (--goal > 0 && b->goal[goal].aim != OHB_WAY_UP && b->goal[goal].aim != OHB_WAY_DOWN) {}
    return goal > 0 && b->goal[goal].aim == OHB_WAY_UP;
}
/* What he is to do himself: where that is, and whether to shoot there. Of several things it is the nearest. */
static int32_t to_do(const OhbFlight *f, int32_t goal, const int32_t at[3], Wants *w) {
    const OhbBattle *b = &f->scene->battle;
    const OhbHeights h = ohb_heights(&f->world->terrain);
    const OhbGoal *g = &b->goal[goal];
    int32_t thing = g->aim == OHB_GUARDIAN || g->aim == OHB_DESTROY_ONE ? g->number[0] : -1;
    for (int32_t i = 1; g->aim == OHB_DESTROY && i <= g->number[0]; i++) if (is_whole(&b->actors.actor[g->number[i]]) &&
        (thing < 0 || ohb_far(at, b->actors.actor[g->number[i]].at) < ohb_far(at, b->actors.actor[thing].at))) thing = g->number[i];
    if (thing >= 0) { attacks(f, thing, w); return thing; }
    memcpy(w->at, ohb_goal_place(b, goal), sizeof w->at);
    /* Leave the shuttle room to turn. It can be hurt by our hull. */
    if (g->aim == OHB_ESCORT) w->near = NEAR + 6;
    if (g->aim == OHB_WAY_DOWN) w->at[1] = at[1] < 0 ? at[1] : -4 * UNIT;
    /* A checkpoint is a circle on the map (goals.c, points). Even a
     * marker inside a tunnel can carry the height of the ground above.
     * Stay on this side of the roof until told to leave the tunnel. */
    if (g->aim == OHB_CHECKPOINT && at[1] < 0 && !(w->at[1] >= 0 && is_outside(b, goal))) w->at[1] = at[1], w->checkpoint = g->time > 0;
    if (g->aim == OHB_WAY_UP || (g->aim == OHB_CHECKPOINT && w->at[1] >= 0)) {                       /* over the roofs, too */
        const int32_t low = ohb_below(&h, w->at[0], OHB_OPEN, w->at[2]);
        w->at[1] = (low < 0 ? 0 : low) + 14 * UNIT;
    }
    if (g->aim == OHB_JUMP) w->at[1] += 9 * UNIT;
    return -1;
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
/* Out in the open he goes over what is in his way, straight up first if need be. 0 when he would not get there from above either, or not see what he wants to
 * shoot at. */
static int over_it(const OhbSolids *all, const int32_t at[3], const int32_t to[3], int shoots, int32_t next[3]) {
    float way[3], it[3];
    way_to(at, to, way);
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]) + 0.001f;
    int32_t high = at[1] > to[1] ? at[1] : to[1];
    if (at[1] < 0 || to[1] < 0) return 0;
    for (int i = 0; i < all->things; i++) {
        const OhbObstacle *t = &all->thing[i];
        way_to(at, t->at, it);
        const float ahead = (it[0] * way[0] + it[2] * way[2]) / flat, aside = fabsf(it[0] * way[2] - it[2] * way[0]) / flat, far = (float)t->radius / UNIT + 2;
        if (ahead > -far && ahead < flat + far && aside < far && t->at[1] + t->high[1] > high) high = t->at[1] + t->high[1];
    }
    for (int k = 0; k <= 16; k++) {
        const int32_t top = ohb_below(&all->ground, ohb_add(at[0], (int32_t)(way[0] * (float)k / 16 * UNIT)), OHB_OPEN, ohb_add(at[2], (int32_t)(way[2] * (float)k / 16 * UNIT)));
        if (top > high) high = top;
    }
    const int32_t above[3] = { to[0], high + 3 * UNIT, to[2] }, here[3] = { at[0], high + 3 * UNIT, at[2] };
    if (shoots ? !in_sight(all, above, to) : !fits(all, above, to)) return 0;
    memcpy(next, fits(all, at, above) ? above : here, sizeof above);
    return 1;
}
/* The level as it is now, and all that stands about there, near or not. A guardian is only there while they are after him. */
static void sees_ways(OhbWays *ways, const OhbFlight *f, const OhbHeights *h) {
    const OhbActors *all = &f->scene->battle.actors;
    OhbObstacle thing[OHB_STANDING];
    int things = 0;
    if (!ohb_ways_look(ways, h, &f->world->quakes, f->several.steps)) return;
    for (int32_t i = 0; i < all->actors && things < OHB_STANDING; i++) {
        const OhbActor *a = &all->actor[i];
        const OhbActorType *t = ohb_actor_type(all, a);
        if (a->toughness > 0 && ohb_actor_solid(t) && !t->guardian) thing[things++] = ohb_actor_box(a, t);
    }
    ohb_ways_about(ways, thing, things);
}
/* Where he flies to just now, to get there: as far on the way as his ship fits through straight. Steers: he is asked again and again, and knows where he has been. */
static int looks(OhbBot *o, OhbWays *ways, const OhbFlight *f, const OhbSolids *all, const int32_t at[3], const Wants *w, int steers) {
    const OhbQuakes *q = &f->world->quakes;
    const OhbHeights h = all->ground;
    OhbWay way;
    o->waits = o->opens = 0, o->close = at[1] < 0;
    if (at[1] >= 0 && w->at[1] >= 0) over_hills(&h, at, w->at, w->shoots ? 45 : 60, o->next); else memcpy(o->next, w->at, sizeof o->next);
    if (o->lost <= LOST) o->lost++;
    if (!ways || w->sees || fits(all, at, w->at)) { o->lost = 0, o->door.cell = -1; return 1; }
    sees_ways(ways, f, &h);
    /* A second switch on the way to the first is a detour. As soon
     * as that opens, resume the trip to the first switch, instead of
     * flying all the way back to its door to ask where the switch is. */
    if (o->tries > TRIES) o->door.cell = -1;
    while (o->door.cell >= 0 && !ohb_ways_shut(ways, &h, q, &o->door)) {
        if (!o->depth) { o->door.cell = -1; break; }
        o->door = o->back[--o->depth], o->tries = 0;
    }
    const int mark = w->checkpoint && ohb_ways_checkpoint(ways, &h, q, at, w->at, &way);
    if (!mark && !ohb_ways_find(ways, &h, q, at, w->at, &way)) { o->door.cell = -1; return 0; }
    o->lost = 0;
    if (!mark && o->door.cell < 0 && way.door.cell < 0 && way.points == 1) {
        if (!memcmp(o->next, w->at, sizeof o->next)) over_it(all, at, w->at, w->shoots, o->next);
        return 1;
    }
    if (o->door.cell < 0 && way.door.cell >= 0 && way.points < 14) o->door = way.door, o->depth = o->tries = 0;   /* near enough to get through it once it is open */
    if (o->door.cell >= 0) {
        OhbWay there;
        const OhbDoor before = o->door;
        const int how = ohb_ways_open(ways, &h, q, &o->door, at, o->next, &there);
        if (o->door.cell != before.cell) {
            if (o->depth < (int32_t)(sizeof o->back / sizeof o->back[0])) o->back[o->depth++] = before;
            o->tries = 0;
        }
        if (how == 2) { o->opens = o->close = 1, o->tries++; return 1; }
        if (how < 0) { o->door.cell = -1; return -1; }      /* another way, when he looks again */
        if (how) way = there;
    }
    int k = 0;
    while (k + 1 < way.points && fits(all, at, way.point[k + 1])) k++;
    if (way.room != o->been) o->been = -1;
    if (!k && way.points && !fits(all, at, way.point[0])) {
        /* The first point can be in a wreck. Pass it if the next part of
         * the path is in plain sight beside the wreck. */
        for (int i = 2; i < way.points && i < 8; i++) if (fits(all, at, way.point[i])) k = i;
        /* He is off to one side, and touches the rock maybe. From the
         * middle of this cell there is a way to that point. */
        if (!k && steers && way.room >= 0 && o->been < 0) {
            if (ohb_far(at, way.middle) < UNIT) o->been = way.room;
            else { memcpy(o->next, way.middle, sizeof o->next), o->close = 1; return 1; }
        }
    }
    /* He is at this point and gets no farther: the next one is behind
     * a building's edge that leaves no room for his whole ship. On to
     * it all the same, along the wall or on a detour. */
    if (o->stuck && k + 1 < way.points && ohb_far(at, way.point[k]) < 3 * UNIT / 2) k++;
    if (!way.points) { memcpy(o->next, at, sizeof o->next), o->waits = 1; return 1; }
    o->waits = way.door.cell >= 0 && k == way.points - 1;
    if (at[1] >= 0 && ohb_far(at, way.point[k]) > 60 * UNIT) over_hills(&h, at, way.point[k], 60, o->next); else memcpy(o->next, way.point[k], sizeof o->next), o->close = 1;
    if (o->close && !fits(all, at, o->next)) over_it(all, at, way.point[k], 0, o->next);
    return 1;
}

/* With one or two bolts the Valkyrie fires half a unit below the
 * sight (weapons.c, guns). A pilot can see the switch while both
 * guns hit a ledge. If the upper half is clear from the height of
 * the guns, this says where to aim to hit that. */
static int over_ledge(const OhbHeights *h, const int32_t at[3], const int32_t it[3], int32_t aim[3]) {
    /* The bolts fly beside the line of sight and land lower, too. */
    const int32_t low[3] = { at[0], at[1] - UNIT / 2, at[2] }, lands[3] = { it[0], it[1] - UNIT / 2, it[2] };
    if (ohb_ways_sees(h, low, lands)) return 0;
    const OhbBlock *box = &(it[1] < 0 ? h->cave_box : h->box)[ohb_cell(it[2])][ohb_cell(it[0])];
    const int32_t high[3] = { it[0], it[1] + (box->top * 256 - it[1]) / 2, it[2] };
    if (box->bottom * 256 >= it[1] || high[1] <= it[1] || !ohb_ways_sees(h, low, high)) return 0;
    aim[0] = high[0], aim[1] = high[1] + UNIT / 2, aim[2] = high[2];
    return 1;
}
static int around(const OhbSolids *all, const int32_t at[3], const int32_t to[3], int again, int32_t out[3]);
static int bears(const OhbSolids *all, const int32_t at[3], const int32_t it[3], int box);
/* The same destinations, terrain tests and doors, with neither steering
 * nor a live bot. A fresh search also sees quakes since the last query. */
int ohb_bot_guide(const OhbFlight *f, int32_t goal, int32_t actor, int32_t pickup, const OhbDoor *gate, OhbGuide *out) {
    const OhbBattle *b = &f->scene->battle;
    const int32_t *at = f->ship.at;
    Wants w = { 0 };
    if (pickup >= 0) {
        if (goal >= 0 || actor >= 0 || pickup >= b->gifts || b->gift[pickup].kind < 0) return 0;
        memcpy(w.at, b->gift[pickup].at, sizeof w.at);
    } else if (actor >= 0) {
        if (goal >= 0 || actor >= b->actors.actors || !is_whole(&b->actors.actor[actor])) return 0;
        attacks(f, actor, &w);
    } else {
        if (goal < 0 || goal >= b->goals || b->goal[goal].aim == OHB_SYNC || b->goal[goal].aim == OHB_LAST) return 0;
        actor = to_do(f, goal, at, &w);
    }
    OhbWays *ways = ohb_ways_new();
    if (!ways) return 0;
    OhbBot o;
    ohb_bot_begin(&o, 1, 0);
    if (gate) o.door = *gate;
    const OhbSolids all = ohb_scene_solids(f->scene);
    out->actor = actor;
    memcpy(out->at, w.at, sizeof out->at);
    out->sees = in_sight(&all, at, w.at);
    /* A switch unreachable from this side bars that edge for the next
     * search. The multiplayer pilot keeps the map until the next tick.
     * A one-shot query would forget it and try that edge forever. */
    int result = 0;
    for (int i = 0; i < 8; i++) {
        result = looks(&o, ways, f, &all, at, &w, 0);
        if (result >= 0) break;
    }
    out->found = result > 0;
    ohb_ways_end(ways);
    out->clear = out->found && fits(&all, at, o.next);
    out->waits = o.waits, out->opens = o.opens;
    if (!o.opens || !over_ledge(&all.ground, at, o.next, out->next)) memcpy(out->next, o.next, sizeof out->next);
    out->bears = out->found && o.opens && bears(&all, at, out->next, 1);
    out->gate = o.door;
    /* A wreck can block the next grid point, even with a good route
     * through the level. Leave the decision to turn aside to the caller. */
    memcpy(out->around, at, sizeof out->around);
    out->detour = out->found && !out->clear && !out->opens && around(&all, at, o.next, 0, out->around);
    return 1;
}

/* A route follows the ground and the boxes. A wreck in the middle, or a
 * bend approached too low, can keep him from reaching even the first point.
 * Look for a short clear leg that leaves him facing a clear way back in. */
static int around(const OhbSolids *all, const int32_t at[3], const int32_t to[3], int again, int32_t out[3]) {
    float way[3], leg[3];
    OhbHit hit;
    int32_t last[3];
    memcpy(last, out, sizeof last);
    way_to(at, to, way);
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]);
    const float x = flat > 0.1f ? way[2] / flat : 1, z = flat > 0.1f ? -way[0] / flat : 0;
    float best = 0;
    for (int r = 4; r <= 12; r += 4) for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) {
        if (!i && !j) continue;
        const int32_t p[3] = { ohb_add(at[0], (int32_t)(x * (float)(i * r * UNIT))), at[1] + j * r * UNIT,
                               ohb_add(at[2], (int32_t)(z * (float)(i * r * UNIT))) };
        way_to(at, p, leg);
        if (open_for(all, at, leg, OHB_SOLID_ALL, &hit) < 1 || !fits(all, at, p)) continue;
        way_to(p, to, leg);
        const float clear = open_for(all, p, leg, OHB_SOLID_ALL, &hit);
        const float score = clear + (clear >= 1 && fits(all, p, to) ? 1 : 0) - 0.01f * (float)(r * (i * i + j * j));
        if (score > best) best = score, memcpy(out, p, sizeof p);
    }
    /* The point itself can be inside a wreck. If that would send
     * him on the same failed sidestep, climb or dive to a height
     * from which he can cross instead. */
    if (best > 0 && best < 1 && (again || ohb_far(last, out) < 2 * UNIT) &&
        open_for(all, at, way, OHB_SOLID_ALL, &hit) < 1 && hit.what == OHB_HIT_THING) {
        /* Back a little, too: close to a wall there is no going straight up. */
        for (int back = 0; back <= 8; back += 4) for (int r = 4; r <= 24; r += 4) for (int j = 1; j >= -1; j -= 2) {
            const int32_t p[3] = { ohb_add(at[0], (int32_t)(z * (float)(back * UNIT))), at[1] + j * r * UNIT, ohb_add(at[2], (int32_t)(-x * (float)(back * UNIT))) };
            const int32_t q[3] = { to[0], p[1], to[2] };
            if (fits(all, at, p) && fits(all, p, q)) { memcpy(out, p, sizeof p); return 1; }
        }
    }
    return best > 0;
}

/* Off what he touches. A ship that is pressed on a wall may stay there
 * for good (collide.c): it has to turn away from it before it moves. */
static int away(const OhbSolids *all, const int32_t at[3], int32_t out[3]) {
    float best = 0;
    for (int r = 4; r <= 12; r += 4) for (int k = 0; k < 27; k++) {
        const int32_t p[3] = { ohb_add(at[0], (k % 3 - 1) * r * UNIT), at[1] + (k / 3 % 3 - 1) * r * UNIT, ohb_add(at[2], (k / 9 - 1) * r * UNIT) };
        float least = 1;
        OhbHit hit;
        if (k == 13 || !gets_to(all, at, p)) continue;
        for (int i = 0; i < 6; i++) {
            float side[3] = { 0, 0, 0 };
            side[i / 2] = i & 1 ? 8.0f : -8.0f;
            const float free = open_for(all, p, side, OHB_SOLID_ALL, &hit);
            if (free < least) least = free;
        }
        if (least > best) best = least, memcpy(out, p, sizeof p);
    }
    return best > 0;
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
        /* Inside that radius even a friend whose centre is behind us
         * can be in front of a gun. */
        if (far < wide || (!missiles && ahead > 0 && ahead < 150 && far * far - ahead * ahead < wide * wide)) return 1;
    }
    return 0;
}
/* From there his guns get to it, with whatever energy he has: from either side, and low. */
static int bears(const OhbSolids *all, const int32_t at[3], const int32_t it[3], int box) {
    float way[3];
    way_to(at, it, way);
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]) + 0.001f;
    for (int side = -1; side <= 1; side += 2) {
        const float off[3] = { way[2] / flat * 0.75f * (float)side, -0.5f, -way[0] / flat * 0.75f * (float)side };
        int32_t gun[3], lands[3];
        for (int i = 0; i < 3; i++) gun[i] = ohb_add(at[i], (int32_t)(off[i] * UNIT)), lands[i] = ohb_add(it[i], (int32_t)(off[i] * UNIT));
        if (box ? !ohb_ways_sees(&all->ground, gun, lands) : !in_sight(all, gun, lands)) return 0;
    }
    return 1;
}
/* Another place near by to shoot at it from. Best is one from which the
 * guns get there and hit nothing that they should not. Any other shows
 * it from another side. */
static int elsewhere(OhbBot *o, const OhbSolids *all, const OhbFlight *f, const OhbShip *ship, const int32_t it[3], int box) {
    float way[3], best = 0;
    way_to(ship->at, it, way);
    const float flat = sqrtf(way[0] * way[0] + way[2] * way[2]), x = flat > 0.1f ? way[0] / flat : 0, z = flat > 0.1f ? way[2] / flat : 1;
    for (int r = 4; r <= 16; r += 4) for (int side = -1; side <= 1; side++) for (int up = -1; up <= 1; up++) for (int on = -1; on <= 1; on++) {
        OhbShip there = *ship;
        there.at[0] = ohb_add(ship->at[0], (int32_t)((z * (float)side + x * (float)on) * (float)(r * UNIT)));
        there.at[1] = ohb_add(ship->at[1], up * r * UNIT);
        there.at[2] = ohb_add(ship->at[2], (int32_t)((-x * (float)side + z * (float)on) * (float)(r * UNIT)));
        if ((!side && !up && !on) || (there.at[1] < 0) != (ship->at[1] < 0) || !gets_to(all, ship->at, there.at)) continue;
        way_to(there.at, it, way);
        for (int i = 0; i < 3; i++) there.axis[i][2] = (int32_t)(way[i] / (length(way) + 0.001f) * UNIT);
        const int clear = !harms_friend(&f->scene->battle, &there, NULL, 0) && (box || !trap(f, there.at, way, 7, 0.02f));
        const float score = (float)(1 + bears(all, there.at, it, box) + clear) + (float)chance(o, 100) / 200.0f;
        if (score > best) best = score, memcpy(o->around, there.at, sizeof o->around);
    }
    return best > 0;
}
/* What for: missiles that find it when it is far, rockets when it is near and ahead, and else the guns. */
static void shoots(OhbBot *o, const OhbPilot *me, int laser, float far, float ahead, int friends, OhbAsk *a) {
    const int32_t (*left)[2] = me->arms.ammunition;
    int32_t weapon = laser && !o->opens ? OHB_ARM_SERVO_KINETIC : OHB_ARM_VALKYRIE;
    if (o->opens || friends) {}
    else if (far > 50 && left[OHB_ARM_CLUSTER][0]) weapon = OHB_ARM_CLUSTER;
    else if (far > 40 && left[OHB_ARM_VIPER][0]) weapon = OHB_ARM_VIPER;
    else if (far > 40 && left[OHB_ARM_CRUISE][0]) weapon = OHB_ARM_CRUISE;
    else if (far < 45 && left[OHB_ARM_DEAD_ON][0] && ahead > 0.99f) weapon = OHB_ARM_DEAD_ON;
    else if (left[OHB_ARM_RAPID_FIRE][0]) weapon = OHB_ARM_RAPID_FIRE;
    if (me->arms.weapon != weapon && me->arms.weapon != OHB_ARM_TURBO && !(o->since % 20)) a->chosen = (uint8_t)weapon;
    /* Selection takes effect after this shot. A Dead-On can carry
     * straight on past a turret and hit the shuttle behind it. */
    const int armed = me->arms.weapon;
    if (ahead > (o->opens ? 0.995f : 0.97f - 0.04f * (float)(3 - o->skill)) && far < 150 && (o->opens || (int32_t)chance(o, 100) < k_can[o->skill].shoots) &&
        (!friends || armed == OHB_ARM_VALKYRIE || armed == OHB_ARM_SERVO_KINETIC || armed == OHB_ARM_RAPID_FIRE)) a->does |= OHB_ASKS_FIRE;
    if (me->arms.weapon_energy < 0x6000 && me->arms.energy > 0x8000 && !(o->since % 30)) a->does |= OHB_ASKS_TO_WEAPONS;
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
        o->after = o->door.cell = o->been = -1, o->depth = 0;
        o->veers = o->stuck = o->leaving = o->aside = o->vain = o->jams = o->lost = o->since = o->sees = 0;
        if (!chance(o, 40)) a.does |= OHB_ASKS_FIRE;
        return a;
    }
    const OhbSolids all = ohb_scene_solids(s);
    const int fresh = !o->since || !((f->several.steps + (uint32_t)pilot) % 8);   /* he looks about him so often */
    Wants w = { .near = 0 };
    int32_t thing = -1;                                  /* the one he goes for, whether he sees it or not */
    o->since++;
    if (together) {
        if (o->after >= 0 && (o->after >= b->actors.actors || !is_whole(&b->actors.actor[o->after]))) o->after = -1;
        const OhbGoal *goal = &b->goal[me->now];
        if (o->goal != me->now) o->door.cell = -1, o->depth = 0, o->goal = me->now;
        /* A countdown sends the whole party to the same objective.
         * One wingman can get there while another is still turning. */
        if (goal->time > 0) with = -1;
        /* Keep going for a switch or a guardian. Otherwise a patrol can
         * draw the whole party away from the objective indefinitely. */
        if (with < 0 && (o->door.cell >= 0 || goal->time > 0 || goal->aim == OHB_GUARDIAN || goal->aim == OHB_DESTROY_ONE || goal->aim == OHB_CHECKPOINT)) o->after = -1;
        else if (fresh && (o->after < 0 || o->since % 64 < 8 ||
                           (!is_sought(b, me->now, o->after) && trap_behind(f, ship->at, b->actors.actor[o->after].at)))) {
            o->after = foe(f, &all, ship->at, pilot, with);
            if (with < 0 && o->after >= 0 && !is_sought(b, me->now, o->after)) {
                const OhbActor *it = &b->actors.actor[o->after];
                if (flies(ohb_actor_type(&b->actors, it)) && ohb_far(ship->at, it->at) > 32 * UNIT) o->after = -1;
            }
        }
        if (with >= 0) {
            const int32_t *leader = f->several.ship[with].at;
            const OhbGoal *g = &b->goal[b->pilot[with].now];
            /* Come round the last corner to help with a guardian. The
             * usual escort distance can leave the wingmen out of sight. */
            if (ohb_far(ship->at, leader) > (SEES + 25) * UNIT) o->after = -1;
            else if (g->aim == OHB_DESTROY_ONE || g->aim == OHB_GUARDIAN) {
                const int32_t n = g->number[0];
                const OhbActor *it = &b->actors.actor[n];
                if (is_whole(it) && !it->hidden && ohb_far(it->at, leader) < SEES * UNIT) o->after = n;
            }
        }
        thing = o->after;
        if (with >= 0 && o->after < 0) stays_with(f, &all, pilot, with, &w);
        else if (o->after < 0) thing = to_do(f, me->now, ship->at, &w);
        else attacks(f, o->after, &w);
    } else {
        if (o->after < 0 || o->after >= OHB_PILOTS || !ohb_flies(b, o->after) || s->pilot[o->after].hidden || o->since > 600) o->after = ohb_nearest(b, ship->at, pilot), o->since = 0;
        if (o->after >= 0) memcpy(w.at, f->several.ship[o->after].at, sizeof w.at), memcpy(w.velocity, f->several.ship[o->after].velocity, sizeof w.velocity), w.shoots = w.moves = 1;
        else for (int i = 0; i < 3; i++) w.at[i] = ohb_add(ship->at[i], ship->axis[i][2] * 40);
    }
    if (fresh) o->sees = (int32_t)w.shoots && in_sight(&all, ship->at, w.at);
    w.sees = o->sees && w.shoots;
    if (fresh || !o->since) looks(o, ways, f, &all, ship->at, &w, 1);
    /* Leave room to pull up over a stationary gun. Beneath a low
     * roof, brake to shoot as he would in a cave. */
    const int32_t roof = ohb_above(&all.ground, ship->at[0], ship->at[1], ship->at[2]);
    const int under = ship->at[1] < 0 || o->close ||
                      (w.sees && !w.moves && roof != OHB_OPEN && roof - ship->at[1] < 16 * UNIT);

    float way[3], there[3];
    way_to(ship->at, w.at, there);
    const float far = length(there);
    if (!o->leaving) o->aside = 0;
    const int straight = !o->aside && w.sees && far < 150 && !(w.at[1] >= 0 && !under && far > 60 && !w.moves);   /* he has it before him, */
    const int opens = !o->aside && o->opens;                                                       /* or what opens the door */
    if (o->leaving && (straight || opens || ohb_far(ship->at, o->around) < 2 * UNIT)) o->leaving = 0;
    if (o->leaving) way_to(ship->at, o->around, way);
    else if (straight) {                                 /* where it will be when a bolt gets there */
        for (int i = 0; i < 3; i++) way[i] = there[i] + (float)w.velocity[i] / UNIT * far / 128;
    } else way_to(ship->at, o->next, way);
    int32_t aim[3];                                      /* two seconds of trying with little energy */
    if (opens && o->tries > 15 && me->arms.weapon == OHB_ARM_VALKYRIE && me->arms.weapon_energy <= 0x8000 && over_ledge(&all.ground, ship->at, o->next, aim))
        way_to(ship->at, aim, way);
    if (o->since % 45 == 1) for (int i = 0; i < 2; i++) o->aim[i] = ((float)chance(o, 2001) / 1000.0f - 1.0f) * k_can[o->skill].off;

    const float size = length(way) + 0.001f, ahead = along(ship, way, 2) / size, right = along(ship, way, 0) / size, up = along(ship, way, 1) / size;
    float turn = right + (straight ? o->aim[0] : 0), climb = up + (straight ? o->aim[1] : 0);
    if (ahead < 0) turn = turn < 0 ? -1.0f : 1.0f;       /* it is behind: round */
    const float free = room(&all, ship, 0, 0, under ? 8 : 22);
    if (together && b->goal[me->now].aim == OHB_BEACON_HERE && with < 0 && fabsf(there[0]) < 7 && fabsf(there[2]) < 7 && !(o->since % 30)) a.does |= OHB_ASKS_BEACON;

    /* How fast: full, but for bends, for what he stops before, and for what he would fly into. */
    float speed = 1;
    if (o->leaving) speed = ahead > 0.8f ? 1 : 0.06f;
    else if (opens || (straight && !w.moves && under && far < w.near + 4)) speed = 0;
    else if (!straight && (o->waits ? size < 9 : !w.shoots && far < w.near)) speed = 0;
    else if (under) speed = ahead > 0.95f ? (size > 16 ? 1 : 0.35f + size / 25) : ahead > 0.7f ? 0.3f : 0.06f;
    else if (straight) speed = far < 40 ? 0.62f : 1;
    else if (!w.shoots && !w.near && size < 40 && ahead < 0.95f) speed = ahead > 0.7f ? 0.4f : 0.1f;                 /* he has to meet that */
    if (!straight && with >= 0 && o->after < 0 && !under && far < 30) speed = ahead > 0.3f ? length((float[3]){ (float)w.velocity[0] / UNIT, (float)w.velocity[1] / UNIT, (float)w.velocity[2] / UNIT }) / 16 + (far - w.near) / 24 : 0.1f;
    if (!o->leaving && free < (under ? 0.6f : 0.5f) && speed > 0.31f) speed = under ? 0.1f : 0.31f;

    /* He goes round what he would fly into, and flies off when he has been in one place for too long. */
    if (!(o->since % 60)) {
        o->stuck = speed > 0.05f && ohb_far(ship->at, o->was) < 2 * UNIT ? o->stuck + 1 : 0;
        memcpy(o->was, ship->at, sizeof o->was);
        const int32_t since = ohb_far(ship->at, o->jam);
        if (since > 40 * UNIT) o->jams = 0, memcpy(o->jam, ship->at, sizeof o->jam);
        if (o->stuck > 2) {
            /* The same corner again: what he tried there did not do. */
            if (since < 12 * UNIT) o->jams++; else o->jams = 0, memcpy(o->jam, ship->at, sizeof o->jam);
            const int travels = !straight && !opens;
            if (travels && o->jams % 3 == 2 && away(&all, ship->at, o->around)) o->leaving = 90, o->veers = 0;
            else if (travels && under && around(&all, ship->at, o->next, o->jams > 0, o->around)) o->leaving = 120, o->veers = 0;
            else veers(o, &all, ship, turn, climb, 40);
            o->stuck = 0;
        }
    }
    const float nose[3] = { (float)ship->axis[0][2] / UNIT, (float)ship->axis[1][2] / UNIT, (float)ship->axis[2][2] / UNIT };
    const int holds = (straight || opens) && (harms_friend(b, ship, NULL, 0) || (together && straight && trap(f, ship->at, nose, 7, 0.02f)));
    if (straight || opens) {
        /* He has stopped to shoot. When nothing comes of it (a ledge
         * under the guns, a wreck, a friend who does not move), it
         * takes another place, not more shots. */
        const int32_t left = straight && thing >= 0 ? b->actors.actor[thing].toughness : 0;
        if (left != o->left || speed > 0) o->vain = 0, o->left = left;
        else if (ahead > 0.97f) o->vain += holds ? 3 : 1;
        if (o->vain > VAIN) {
            o->vain = 0;
            if (elsewhere(o, &all, f, ship, straight ? w.at : o->next, !straight)) o->leaving = 180, o->aside = 1;
        }
    }
    if (o->leaving) o->leaving--;
    if (opens) o->veers = 0;
    if (!under && !opens && free < 1 && o->veers <= 0) veers(o, &all, ship, turn, climb, 12);
    if (straight && !w.moves && !under && far < 22 && o->veers <= 0) o->veers = 50, o->veer[0] = (int32_t)chance(o, 3) - 1, o->veer[1] = 1;   /* away over it, and back */
    const int off = o->veers > 0;
    if (off) o->veers--;
    if (off) turn = (float)o->veer[0], climb = (float)o->veer[1], speed = speed < 0.4f ? 0.4f : speed;
    else if (straight && w.moves && far < 14 && ahead > 0) turn += 0.6f;                        /* past him, not through him */
    /* Do not stop on a moving floor, even if it is time to turn
     * round or wait for the next shutter. Finish crossing first. */
    if (under && (ahead < 0 || speed < 0.5f) && free >= 0.5f && ohb_quakes_moving(&f->world->quakes, ship->at)) {
        if (ahead < 0) turn = climb = 0;
        if (speed < 0.5f) speed = 0.5f;
    }
    const float turns = off ? 1 : straight || under ? k_can[o->skill].turns : 1.8f;
    a.turn = stick(turn * turns), a.up = stick(climb * turns);

    const int32_t wants = (int32_t)(0xFFFF * (speed > 1 ? 1 : speed < 0 ? 0 : speed));
    if (ship->throttle < wants - 0x800 || (wants == 0xFFFF && ship->throttle < wants)) a.does |= OHB_ASKS_FASTER;
    if (ship->throttle > wants + 0x800 || (!wants && ship->throttle)) a.does |= OHB_ASKS_SLOWER;
    /* Between two bends, the next mark is the end of a stretch he
     * knows is clear for the whole ship. Leave room to slow for the bend. */
    const int tunnel = together && under && !straight && !opens && !o->leaving && !off &&
                       size > 32 && ahead > 0.995f && speed == 1;
    if ((tunnel || (far > 160 && !under && ahead > 0.9f)) && free >= 1 && me->arms.ammunition[OHB_ARM_TURBO][0] > 0x2000)
        a.does |= OHB_ASKS_TURBO;
    /* A ship left behind a gate may rejoin the others at the start. A bad
     * route must never cost the team a ship every ten seconds for ever.
     * One after the other: when nobody flies, the mission has failed. */
    if (together && (o->lost > LOST || o->jams > JAMS) && o->given_up < GIVE_UP && f->several.steps % OHB_PILOTS == (uint32_t)pilot) {
        int others = 0, gone = 0;
        for (int i = 0; i < OHB_PILOTS; i++) if (i != pilot && b->pilot[i].here) others++, gone += !ohb_flies(b, i);
        if (others && !gone) a.does |= OHB_ASKS_ANOTHER, o->lost = o->jams = 0, o->given_up++;
    }
    if ((straight || opens) && !holds && !o->leaving) {
        const int escort = together && b->goal[me->now].aim == OHB_ESCORT;
        const int guns_only = escort || (straight && (harms_friend(b, ship, w.at, 1) || (together && trap(f, ship->at, there, 10, 0.3f))));
        shoots(o, me, w.laser, straight ? far : size, ahead, guns_only, &a);
    }
    /* Restore a depleted shield while turning away, too. Waiting for a
     * clear shot to do this costs ships on the way out of a base. */
    if (me->arms.shield < 0x6000 && me->arms.energy >= 0x2000 && o->since % 30 == 15) a.does |= OHB_ASKS_TO_SHIELD;
    return a;
}
