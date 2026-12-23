/* walkers.c - see doings.h: things that go along a path, on the ground and in the air */
#include "doings.h"
#include "../math/angle.h"
#include "../math/vector.h"
#include "../math/way.h"

static const double TURN = 10430.378350768575;

/* ---- paths ------------------------------------------------------------- */
static const OhbPath *path_of(const OhbBattle *b, const OhbActorType *t) {
    return t->path >= 0 && t->path < OHB_PATHS && b->path[t->path].points ? &b->path[t->path] : NULL;
}
/* Which of its points that is, past its end or before its beginning too. */
static int32_t on_it(const OhbPath *p, int32_t i) {
    if (p->round) return i < 0 ? p->points - -i % p->points : i % p->points;
    return i < 0 ? -i % p->points : i >= p->points ? p->points - i % p->points - 1 : i;
}
/* On to the next one; at the end of one that does not go round, back again. */
static void next(OhbActor *a, const OhbPath *p) {
    const int32_t i = a->onward == 1 ? a->point + 1 : a->point - 1;
    a->point = on_it(p, i);
    if (a->point != i && !p->round) a->onward = -a->onward;
}
static void nearest(OhbActor *a, const OhbPath *p) {
    int32_t least = 0x40000000;
    for (int i = 0; i < p->points; i++) {
        const int32_t far = ohb_far(a->at, p->point[i]);
        if (far < least) least = far, a->point = i;
    }
}
/* It has come as far as its point, seen along the way from the one before (0x423CA0). */
static int passed(const OhbActor *a, const OhbPath *p) {
    const int32_t *from = p->point[on_it(p, a->onward == 1 ? a->point - 1 : a->point + 1)], *to = p->point[a->point];
    float way[3], here[3];
    for (int i = 0; i < 3; i++) way[i] = (float)ohb_less(to[i], from[i]), here[i] = (float)ohb_less(a->at[i], from[i]);
    const float far = (float)sqrt((double)way[0] * way[0] + (double)way[1] * way[1] + (double)way[2] * way[2]);
    ohb_v_unit(way, way);
    return ohb_whole((double)way[1] * here[1] + (double)here[2] * way[2] + (double)way[0] * here[0]) >= far;
}

/* ---- on the ground ----------------------------------------------------- */
/* From point to point (0x4231B0); a tank leans as the ground does (0x423480). */
static void walks(OhbBattle *b, OhbActor *a, const OhbActorType *t, const OhbPath *p) {
    const int32_t *to = p->point[a->point];
    ohb_aim(a->at, to, &a->goal_angle[0], &a->goal_angle[2]);
    a->at[1] = to[1];
    const int32_t x = ohb_less(to[0], a->at[0]), z = ohb_less(to[2], a->at[2]);
    if ((x < 0 ? -x : x) < 0x80000 && (z < 0 ? -z : z) < 0x80000) next(a, p), ohb_aim(a->at, p->point[a->point], &a->goal_angle[0], &a->goal_angle[2]);
    const int32_t round = mul16(t->turn + a->quick[1], b->seconds), by = mul16(t->speed + a->quick[0], b->seconds), pitch = ohb_angle((uint32_t)a->angle[0]).cosine;
    const OhbSinCos heading = ohb_angle((uint32_t)a->angle[2]);
    if (t->kind == 62) {
        const int32_t *at = a->at, r = t->radius;
        #define HIGH(dx, dz) ohb_below(&b->ground, at[0] + (dx), at[1], at[2] + (dz))
        const int32_t ax = mul16(r, a->axis[0][2]), az = mul16(r, a->axis[2][2]), sx = mul16(r, a->axis[0][0]), sz = mul16(r, a->axis[2][0]);
        const int32_t climbs = HIGH(-ax, -az) - HIGH(ax, az), leans = HIGH(-sx, sz) - HIGH(sx, -sz);
        #undef HIGH
        a->goal_angle[0] = ohb_whole(ohb_fpatan(climbs, r * 2) * TURN), a->goal_angle[1] = ohb_whole(ohb_fpatan(leans, r * 2) * TURN);
        a->angle[0] += mul16(a->goal_angle[0] - a->angle[0], round), a->angle[1] += mul16(a->goal_angle[1] - a->angle[1], round);
    }
    a->angle[2] = (mul16((int16_t)(a->goal_angle[2] - a->angle[2]), round) + a->angle[2]) & 0xFFFF;
    a->at[0] += mul16(by, mul16(heading.sine, pitch));
    a->at[1] = t->origin[1] + ohb_below(&b->ground, a->at[0], a->at[1], a->at[2]);
    a->at[2] += mul16(by, mul16(heading.cosine, pitch));
}
void ohb_doing_walks(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbPath *p = path_of(b, t);
    if (!p) return;
    if (!a->state) a->state = 2, nearest(a, p);
    else if (a->state == 2) {
        const int32_t *here = p->point[a->point];
        for (int i = 0; i < 3; i++) a->at[i] = here[i];
        a->state = 3;
        if (t->kind == 62) {                             /* already turned to the next one */
            next(a, p);
            const int32_t *to = p->point[a->point], heading = ohb_whole(ohb_fpatan(ohb_less(to[0], here[0]), ohb_less(to[2], here[2])) * TURN);
            a->angle[2] = heading > 0x8000 ? heading | ~0xFFFF : heading < -0x8000 ? heading & 0xFFFF : heading;
        }
    } else if (a->state == 3) walks(b, a, t, p);
    ohb_doing_fires(b, a, t, 0x200000, t->bolt);
}

/* ---- in the air -------------------------------------------------------- */
enum { SEEKS = 2, FLIES = 3, RISES = 400, LANDS = 1000, STOPS = 1001, STAYS = 2000, RISES_AGAIN = 2001, GOES_HOME = 3000 };
enum { AT_IT = 0x7FEE0, NEAR_IT = 0x17FCA0, FOUR_SECONDS = 0x40000 };

static void flies(OhbBattle *b, OhbActor *a, const OhbActorType *t, const int32_t at[3], int32_t speed) {
    int32_t to[3] = { at[0], at[1], at[2] };
    ohb_doing_steers(b, a, t, (float)speed, (float)(t->turn + a->quick[1]), 0.5f, to, OHB_FLY_AT);
}
static void flies_on(OhbBattle *b, OhbActor *a, const OhbActorType *t, const OhbPath *p) {
    flies(b, a, t, p->point[a->point], t->speed + a->quick[0]);
    if (passed(a, p)) next(a, p);
}
static void gets_away(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const int32_t at[3] = { a->at[0], a->at[1], a->at[2] };
    a->toughness = 0;
    ohb_burst_round(b, at, 0);
    b->host.say_of(b->host.who, t->escaped);
}
/* From point to point; at the last one it has got away (0x421D90). */
void ohb_doing_traveller(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbPath *p = path_of(b, t);
    if (!p) return;
    const int32_t *to = p->point[a->point];
    if (!a->state) a->state = SEEKS, nearest(a, p);
    else if (a->state == SEEKS) {
        if (ohb_within(to, a->at, AT_IT)) a->state = FLIES;
        if (!p->ground) { flies(b, a, t, to, t->speed + a->quick[0]); return; }
        for (int i = 0; i < 3; i++) a->at[i] = to[i];
        a->state = FLIES;
    } else if (a->state == FLIES) {
        if (p->points - a->point == 1 && ohb_within(to, a->at, AT_IT)) gets_away(b, a, t);
        flies_on(b, a, t, p);
    }
}
/* It rises for four seconds; 1 when they are over. */
static int rises(OhbBattle *b, OhbActor *a) {
    a->at[1] += mul16(0x40000, b->seconds), a->timer += b->seconds, a->angle[2] += mul16(0x1000, b->seconds);
    if (a->timer <= FOUR_SECONDS) return 0;
    a->timer = 0;
    return 1;
}
/* A shuttle that takes off, flies to the end of its path, lands, stays there for four seconds and flies back (0x4220F0); and one that
 * does so once, and then is gone into the clouds: he has failed (0x422790). */
void ohb_doing_shuttle(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const OhbPath *p = path_of(b, t);
    const int once = t->kind == 52;
    if (!p) return;
    const int32_t *to = p->point[a->point];
    switch (a->state) {
    case 0: a->state = RISES, a->timer = 0, a->angle[0] = 0; break;
    case RISES: if (rises(b, a)) a->state = SEEKS; break;
    case SEEKS:
        if (once) ohb_aim(a->at, to, &a->goal_angle[0], &a->goal_angle[2]);
        if (ohb_within(to, a->at, once ? AT_IT : NEAR_IT)) a->state = FLIES;
        if (once) ohb_doing_glides(b, a, t, t->speed + a->quick[0], t->turn + a->quick[1]);
        else flies(b, a, t, to, t->speed + a->quick[0]);
        break;
    case FLIES:
        if ((once || a->onward == 1 ? p->points - a->point == 1 : !a->point) && ohb_within(to, a->at, once ? AT_IT : NEAR_IT)) a->state = STOPS, a->goal_angle[0] = 0;
        flies_on(b, a, t, p);
        break;
    case STOPS: {                                        /* it turns away from him, it seems: his ship's place, and its own way */
        int32_t there[3];
        for (int i = 0; i < 3; i++) there[i] = b->ship.at[i] + mul16(a->axis[i][2], 0x80000);
        flies(b, a, t, there, 0);
        if (a->velocity[2] <= 20) a->state = LANDS, a->velocity[2] = 0;
        break;
    }
    case LANDS: {
        const int32_t most = mul16(t->turn + a->quick[1], b->seconds);
        int32_t pitch = -a->angle[0];
        a->at[1] -= mul16(0x40000, b->seconds), a->angle[2] += mul16(0x1000, b->seconds);
        if (pitch > most) pitch = most;
        if (pitch < -most) pitch = -most;
        a->angle[0] += mul16(pitch, b->seconds), a->angle[1] += mul16(-a->angle[1], b->seconds);
        if (t->origin[1] + ohb_below(&b->ground, a->at[0], a->at[1], a->at[2]) <= a->at[1]) break;
        a->state = STAYS, a->timer = 0, a->onward = a->onward == 1 ? -1 : 1;
        break;
    }
    case STAYS:
        a->timer += b->seconds;
        if (a->timer > FOUR_SECONDS) a->state = once ? RISES_AGAIN : RISES, a->timer = 0;
        break;
    case RISES_AGAIN: if (rises(b, a)) a->state = GOES_HOME; break;
    case GOES_HOME: {
        const int32_t clouds[3] = { a->at[0], b->clouds, a->at[2] };
        if (ohb_within(clouds, a->at, AT_IT)) b->failed = 1, gets_away(b, a, t);
        flies(b, a, t, clouds, t->speed + a->quick[0]);
        break;
    }
    default: break;
    }
}
