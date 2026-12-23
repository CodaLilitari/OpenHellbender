/* pilots.c - see doings.h: things that fly as a ship does */
#include "doings.h"
#include "../flight/ship.h"
#include "../math/angle.h"
#include "../math/vector.h"
#include "../math/way.h"

#include <string.h>

static const double RADIANS = 9.58737992401123e-05, TURN = 10430.378350768575;
#define SCALE (1.0 / 65536.0)

/* A way in the world along something's own axes, and back; each sum in the original's order. */
static void own(float out[3], const int32_t m[3][3], const float v[3]) {                 /* 0x487A50 */
    #define P(row, column) ((double)m[row][column] * v[row] * SCALE)
    const float x = (float)(P(2, 0) + P(0, 0) + P(1, 0)), y = (float)(P(0, 1) + P(2, 1) + P(1, 1)), z = (float)(P(0, 2) + P(2, 2) + P(1, 2));
    out[0] = x, out[1] = y, out[2] = z;
}
static void own_his(float out[3], const int32_t m[3][3], const float v[3]) {             /* 0x487C50 */
    const float x = (float)(P(1, 0) + P(2, 0) + P(0, 0)), y = (float)(P(2, 1) + P(0, 1) + P(1, 1)), z = (float)(P(0, 2) + P(1, 2) + P(2, 2));
    #undef P
    out[0] = x, out[1] = y, out[2] = z;
}
static void worlds(float out[3], const int32_t m[3][3], const float v[3]) {              /* 0x487940 */
    #define P(row, column) ((double)m[row][column] * v[column] * SCALE)
    const float x = (float)(P(0, 1) + P(0, 2) + P(0, 0)), y = (float)(P(1, 2) + P(1, 0) + P(1, 1)), z = (float)(P(2, 0) + P(2, 1) + P(2, 2));
    #undef P
    out[0] = x, out[1] = y, out[2] = z;
}

/* ---- who sees whom ----------------------------------------------------- */
static OhbSees cone(const float to[3], double within) {
    const float flat = (float)sqrt((double)to[2] * to[2] + (double)to[0] * to[0]);
    if (!(to[2] > 0.0f)) return OHB_BEHIND;
    return fabs((double)ohb_angle_of(to[0], to[2])) < within && fabs((double)-ohb_angle_of(to[1], flat)) < within ? OHB_AHEAD : OHB_BESIDE;
}
OhbSees ohb_doing_seen(const OhbBattle *b, const OhbActor *a) {
    float to[3];
    for (int i = 0; i < 3; i++) to[i] = (float)ohb_less(a->at[i], b->quarry->at[i]);
    own_his(to, (const int32_t (*)[3])b->quarry->axis, to);
    return cone(to, 0.5235987755833333);
}
OhbSees ohb_doing_sees(const OhbBattle *b, OhbActor *a) {
    float to[3];
    for (int i = 0; i < 3; i++) to[i] = (float)ohb_less(b->quarry->at[i], a->at[i]);
    own(to, (const int32_t (*)[3])a->axis, to);
    return (OhbSees)(a->sees = cone(to, 0.2617993950843811));
}

OhbView ohb_doing_view(const OhbBattle *b, OhbActor *a) {
    const double narrow = 0.5235987755833333;
    const OhbBody *him = b->quarry;
    const float across = ohb_half_turn((double)ohb_half_turn((double)him->angle[2] * RADIANS) - ohb_half_turn((double)a->angle[2] * RADIANS));
    const float along = ohb_half_turn((double)ohb_half_turn((double)him->angle[0] * RADIANS) - ohb_half_turn((double)a->angle[0] * RADIANS));
    const int same_way = fabs((double)across) < narrow && fabs((double)along) < narrow;
    const OhbSees his = ohb_doing_seen(b, a), its = ohb_doing_sees(b, a);
    if (his == OHB_AHEAD && its == OHB_AHEAD) return OHB_VIEW_NOSES;
    if (same_way && its == OHB_AHEAD) return OHB_VIEW_CHASES;
    if (same_way && his == OHB_AHEAD) return OHB_VIEW_CHASED;
    return its == OHB_BEHIND ? OHB_VIEW_PAST : its == OHB_BESIDE ? OHB_VIEW_BESIDE : OHB_VIEW_OTHER;
}

/* ---- flying ------------------------------------------------------------ */
#define KIND(k) ((uint64_t)1 << (k))
#define FLYERS (KIND(7) | KIND(38) | KIND(39) | KIND(53) | KIND(54) | KIND(55) | KIND(56) | KIND(57) | KIND(58))   /* and 64 */
#define LOW_ONES (KIND(43) | KIND(44) | KIND(45) | KIND(59) | KIND(60) | KIND(61))    /* ... and these, but in caves too */
static int one_of(int32_t kind, uint64_t kinds) { return kind == 64 ? kinds >> 7 & 1 : (uint32_t)kind < 64 && kinds >> kind & 1; }

/* Those that come within 8 units of one another push off, to one side and to the other in turn (0x493320). */
static void keep_apart(OhbBattle *b, OhbActor *a) {
    for (int i = 0; i < b->actors.actors; i++) {
        const OhbActor *o = &b->actors.actor[i];
        int close = o->near && one_of(ohb_actor_type(&b->actors, o)->kind, FLYERS | KIND(49));
        for (int k = 0; k < 3 && close; k++) {
            const int32_t d = ohb_less(a->at[k], o->at[k]);
            close = (d < 0 ? -d : d) <= 0x80000;
        }
        if (!close) continue;
        b->aside = !b->aside;
        const int32_t off = b->host.chance(b->host.who) * 8;
        a->push[0] += b->aside ? off : -off;
    }
}
/* No more of a turn in the way that it already turns as fast as it may. */
static float held(float turn, float most, float rate) {
    if (most <= rate) return turn > 0.0f ? 0.0f : turn;
    return -most >= rate && turn < 0.0f ? 0.0f : turn;
}
/* Between what is below it and what is above it, by its size; half way where there is no room. */
static void between(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    const int up = one_of(t->kind, FLYERS), low_one = one_of(t->kind, LOW_ONES);
    const int32_t *at = a->at, size = t->size;
    #define ABOVE(y) (up || low_one ? ohb_below(&b->ground, at[0], (y), at[2]) + size : at[1])
    int32_t low = ABOVE(at[1]);
    if (up && low < size) low = size;
    const float most = (float)(ohb_above(&b->ground, at[0], at[1], at[2]) - size);
    float least = (float)low;
    if (most < least) {
        low = ABOVE(ohb_whole((double)most - 1.0));
        if (up && low < size) low = size;
        least = (float)low;
    }
    #undef ABOVE
    const float y = (float)at[1];
    if (y >= least && y <= most) return;
    a->at[1] = ohb_whole(least < most ? y < least ? least : most : ((double)least + most) * 0.5);
}

void ohb_doing_steers(OhbBattle *b, OhbActor *a, const OhbActorType *t, float speed, float turn, float boost, int32_t to[3], OhbFly how) {
    const float step = (float)((double)b->seconds * SCALE);
    keep_apart(b, a);
    const float at[3] = { (float)a->at[0], (float)a->at[1], (float)a->at[2] };
    float velocity[3] = { (float)a->velocity[0], (float)a->velocity[1], (float)a->velocity[2] };
    const float pitch = (float)((double)a->angle[0] * RADIANS), bank = (float)((double)a->angle[1] * RADIANS), heading = (float)((double)a->angle[2] * RADIANS);
    /* How fast it turns: pitch, heading, bank. */
    float rate[3] = { (float)((double)a->rate[1] * RADIANS), (float)((double)a->rate[2] * RADIANS), (float)((double)a->rate[0] * RADIANS) };
    const float push[3] = { (float)a->push[0], (float)a->push[1], (float)a->push[2] };
    float twist[3] = { (float)a->twist[0], (float)a->twist[1], (float)a->twist[2] };
    ohb_v_scale(twist, twist, 0.0009587379754520953f);
    const float most = (float)((double)turn * RADIANS - 0.5235999822616577f + 0.5235999822616577f);

    float way[3], mine[3];
    for (int i = 0; i < 3; i++) way[i] = (float)ohb_less(to[i], a->at[i]);
    const float far = (float)sqrt((double)way[0] * way[0] + (double)way[1] * way[1] + (double)way[2] * way[2]);
    if (!one_of(t->kind, (LOW_ONES & ~KIND(45)) | KIND(50))) {
        /* Not into the ground. The original wants to look a frame ahead, but reckons how fast it goes in the world only further down: what
         * it takes is left on the stack by a call before, the way of another thing or no number at all. Ours looks where the thing is. */
        const int32_t low = ohb_below(&b->ground, a->at[0], a->at[1], a->at[2]) + t->size;
        if (to[1] < low) {
            OhbHit hit;
            to[1] = low, way[1] = (float)ohb_less(low, a->at[1]);
            memset(&hit, 0, sizeof hit), hit.when = 0x10000;
            b->host.trace(b->host.who, a->at, a->at, 251, &hit);
            if (hit.hit) for (int i = 0; i < 3; i += 2) to[i] = hit.at[i], way[i] = (float)ohb_less(to[i], a->at[i]);
        }
    }
    if (how == OHB_FLY_AWAY) ohb_v_scale(way, way, -1.0f);
    const float flat = (float)sqrt((double)way[2] * way[2] + (double)way[0] * way[0]);
    own(mine, (const int32_t (*)[3])a->axis, way);
    const double aside = sqrt((double)mine[1] * mine[1] + (double)mine[0] * mine[0]);
    const float off = (float)aside, up = aside == 0.0 ? 1.0f : (float)((double)mine[1] / off), right = aside == 0.0 ? 0.0f : (float)((double)mine[0] / off);

    /* Slow, or almost there, it only turns; else it leans into the turn. */
    const int leans = off >= 65536.0f && velocity[2] >= 65536.0f && (a->state != 2000 || far >= 524288.0f);
    float goal_bank = 0.0f, goal_heading = ohb_angle_of(way[0], way[2]), goal_pitch = -ohb_angle_of(way[1], flat), most_pitch = most, most_heading = most;
    if (leans) {
        const float x = mine[0], y = (float)fabs((double)mine[1]);
        goal_bank = -(x == 0.0f ? 0.0f : ohb_angle_of(x, y));
        most_heading = (float)((double)right * most), most_pitch = (float)-((double)most * up);
    }
    if (how == OHB_FLY_LEADING || how == OHB_FLY_BACK_LEADING) {
        ohb_doing_leads(b, a, t);
        goal_heading = (float)((double)a->lead[2] * RADIANS), goal_pitch = (float)((double)a->lead[0] * RADIANS);
    }

    /* What turns it: toward there, less the faster it turns already. */
    float round[3];
    round[0] = (float)(((double)goal_pitch - pitch) * 4.0);
    round[1] = (float)((double)ohb_half_turn((double)ohb_half_turn(goal_heading) - ohb_half_turn(heading)) * 4.0);
    const float lean = ohb_half_turn((double)ohb_half_turn(goal_bank) - ohb_half_turn(bank));
    round[0] = (float)((double)rate[0] * -2.5 + round[0]), round[1] = (float)((double)rate[1] * -2.5 + round[1]);
    round[2] = (float)((double)lean * 5.0 - (double)rate[2] * 2.5);
    round[0] = held(round[0], most_pitch, rate[0]), round[1] = held(round[1], most_heading, rate[1]);
    for (int i = 0; i < 3; i++) round[i] = (float)((double)round[i] + twist[i]);
    for (int i = 0; i < 3; i++) rate[i] = (float)((double)round[i] * step + rate[i]);
    const float next_pitch = ohb_half_turn((float)((double)rate[0] * step + pitch)), next_heading = ohb_half_turn((float)((double)rate[1] * step + heading));
    const float next_bank = ohb_half_turn((float)((double)rate[2] * step + bank));

    /* What moves it: 8 units a second more each second, till it is as fast as it should be, and hardly any slip. */
    float go[3] = { 0, 0, 0 }, thrust = 524288.0f, over[3];
    if (how == OHB_FLY_BACK || how == OHB_FLY_BACK_LEADING) {
        if (speed > 0.0f) speed = -speed;
        thrust = -524288.0f;
    }
    go[2] = (float)((double)boost * thrust);
    if (velocity[2] >= speed && go[2] > 0.0f) go[2] = -velocity[2];
    if (velocity[2] <= speed && go[2] < 0.0f) go[2] = -velocity[2];
    go[0] = (float)((double)velocity[0] * -0.1 + go[0]), go[1] = (float)((double)velocity[1] * -0.1 + go[1]);
    for (int i = 0; i < 3; i++) go[i] = (float)((double)go[i] + push[i]);
    for (int i = 0; i < 3; i++) velocity[i] = (float)((double)go[i] * step + velocity[i]);
    worlds(over, (const int32_t (*)[3])a->axis, velocity);

    for (int i = 0; i < 3; i++) a->at[i] = ohb_whole((double)step * over[i] + at[i]);
    for (int i = 0; i < 3; i++) a->velocity[i] = ohb_whole(velocity[i]);
    a->angle[1] = ohb_whole(next_bank * TURN), a->angle[0] = ohb_whole(next_pitch * TURN), a->angle[2] = ohb_whole(next_heading * TURN);
    a->rate[0] = ohb_whole(rate[2] * TURN), a->rate[1] = ohb_whole(rate[0] * TURN), a->rate[2] = ohb_whole(rate[1] * TURN);
    if (a->goal_angle[0] > 0x4000) a->goal_angle[0] = 0x8000 - a->goal_angle[0], a->goal_angle[2] += 0x8000;
    if (a->goal_angle[0] < -0x4000) a->goal_angle[0] += 0x8000, a->goal_angle[2] += 0x8000;
    a->far = ohb_whole(far);
    between(b, a, t);
    for (int i = 0; i < 3; i++) a->push[i] = a->twist[i] = 0;
}

void ohb_doing_falls(OhbBattle *b, OhbActor *a, const OhbActorType *t) {
    int32_t axis[3][3];
    a->angle[0] += b->seconds / 4;
    if (a->angle[0] >= 0x1FFF) a->angle[0] = 0x1FFF;
    a->angle[1] += b->seconds / 2;
    ohb_ship_axes(axis, a->angle);
    const int32_t by = mul16(t->speed + a->quick[0], b->seconds);
    for (int i = 0; i < 3; i++) a->at[i] = ohb_add(a->at[i], mul16(by, axis[i][2]));
    if (a->at[1] < ohb_below(&b->ground, a->at[0], a->at[1], a->at[2])) a->toughness = 0, ohb_actor_blows_up(b, a, t);
    a->reload += b->seconds * 2;
    if (a->reload <= 0x10000) return;
    a->reload -= 0x10000;
    ohb_flash(b, a->at, t->radius / 2);
}

int ohb_doing_too_tight(const OhbActor *a, const OhbActorType *t, int32_t turn) {
    const double r = fabs((double)a->velocity[2] / ((double)turn * RADIANS)), wide = r + t->radius + 131072.0;
    return ohb_whole(sqrt(wide * wide - r * r)) >= a->far;
}

/* Without a pilot's care (0x407960): along its nose, which it turns toward its goal_angle. How it leans for the eye, the original reckons with
 * the two places' numbers mixed up. */
void ohb_doing_glides(OhbBattle *b, OhbActor *a, const OhbActorType *t, int32_t speed, int32_t turn) {
    const int32_t was[3] = { a->at[0], a->at[1], a->at[2] }, round = mul16(turn, b->seconds), by = mul16(speed, b->seconds);
    const OhbSinCos pitch = ohb_angle((uint32_t)a->angle[0]), heading = ohb_angle((uint32_t)a->angle[2]);
    const int32_t aside = mul16(heading.sine, pitch.cosine), ahead = mul16(heading.cosine, pitch.cosine);
    const int32_t leans = mul16((int16_t)(a->goal_angle[2] - a->angle[2]), round);
    if (a->state != 203) a->angle[0] += mul16(a->goal_angle[0] - a->angle[0], round);
    if (a->state != 202) a->angle[1] = -(leans / 2);
    a->angle[2] = (a->angle[2] + leans) & 0xFFFF;
    a->at[0] += mul16(by, aside), a->at[1] += mul16(by, -pitch.sine), a->at[2] += mul16(by, ahead);
    const int32_t low = ohb_below(&b->ground, a->at[0], a->at[1], a->at[2]) + t->size;
    if (a->at[1] < low) a->at[1] = low;
    const int32_t high = ohb_above(&b->ground, a->at[0], a->at[1], a->at[2]) - t->size;
    if (a->at[1] > high) a->at[1] = high;
    const int32_t one[3] = { a->at[0], was[0], 0 }, other[3] = { 0, a->at[2], was[2] };
    a->lean[0] = -ohb_whole(ohb_fpatan(ohb_less(a->at[1], was[1]), ohb_far(one, other)) * TURN);
}
